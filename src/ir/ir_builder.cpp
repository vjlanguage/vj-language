#include <tuple>
#include <array>
#include "vj/compiler_host_identity.hpp"
#include "vj/ir_host_contract.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/arena.hpp"
#include "vj/ir_builder.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/types.hpp"
#include "vj/comptime_eval.hpp"
#include "vj/symbol_table.hpp"
#include "vj/scope.hpp"
#include "vj/exceptions.hpp"
#include "vj/token.hpp"
#include "vj/type.hpp"
#include "vj/source_task_contract.hpp"
#include "vj/type_view.hpp"
#include "vj/type_impl.hpp"
using enum TypeKind;
using enum TypeFlags;
#include "vj/module.hpp"
#include "vj/platform.hpp"
#include "../semantic/express_function_effect_contracts.hpp"
#include "../semantic/string_function_effect_contracts.hpp"
#include "../semantic/net_http_builtin_contracts.hpp"

using enum Visibility;
using enum ASTPatternKind;
using enum ASTTypeExprKind;
#include "vj/symbol_table_impl.hpp"

// NOLINTBEGIN(readability-function-size): this file is the intentionally
// cohesive IR lowering dispatcher; structural extraction is tracked separately.
// NOLINTBEGIN(clang-analyzer-unix.Malloc): IR operands transfer ownership to
// instructions through the builder API, which the analyzer cannot model.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <assert.h>
#include <algorithm>
#include <limits>
#include <filesystem>
#include <new>
#include <span>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <cstdint>
#include <utility>
#include <chrono>

#include "vj/ir_builder_impl.hpp"


// Maximum nesting depth of IR scopes (blocks, loops, if-let branches, match arms).
// 256 is well above any realistic program nesting depth.
#define IR_SCOPE_STACK_MAX 256
enum class IRProgramPhase : uint8_t {
    Idle = 0,
    ImportedFunctions,
    Globals,
    LocalHelpers,
    ExportedFunctions,
    EntryPoints,
    RuntimeInit,
    Finalized,
};

inline constexpr auto IR_PROGRAM_PHASE_IDLE = IRProgramPhase::Idle;
inline constexpr auto IR_PROGRAM_PHASE_IMPORTED_FUNCTIONS = IRProgramPhase::ImportedFunctions;
inline constexpr auto IR_PROGRAM_PHASE_GLOBALS = IRProgramPhase::Globals;
inline constexpr auto IR_PROGRAM_PHASE_LOCAL_HELPERS = IRProgramPhase::LocalHelpers;
inline constexpr auto IR_PROGRAM_PHASE_EXPORTED_FUNCTIONS = IRProgramPhase::ExportedFunctions;
inline constexpr auto IR_PROGRAM_PHASE_ENTRY_POINTS = IRProgramPhase::EntryPoints;
inline constexpr auto IR_PROGRAM_PHASE_RUNTIME_INIT = IRProgramPhase::RuntimeInit;
inline constexpr auto IR_PROGRAM_PHASE_FINALIZED = IRProgramPhase::Finalized;

enum class IRModulePhase : uint8_t {
    None = 0,
    Globals,
    LocalHelpers,
    ExportedFunctions,
    EntryPoints,
};

inline constexpr auto IR_MODULE_PHASE_NONE = IRModulePhase::None;
inline constexpr auto IR_MODULE_PHASE_GLOBALS = IRModulePhase::Globals;
inline constexpr auto IR_MODULE_PHASE_LOCAL_HELPERS = IRModulePhase::LocalHelpers;
inline constexpr auto IR_MODULE_PHASE_EXPORTED_FUNCTIONS = IRModulePhase::ExportedFunctions;
inline constexpr auto IR_MODULE_PHASE_ENTRY_POINTS = IRModulePhase::EntryPoints;

struct CatchFinallyEntry {
    ASTStmt* finally_body;
    bool handler_active;
};

struct ScopeWatermarkEntry {
    size_t sym_watermark;
    size_t local_watermark;
};

// ============================================================================
// IR Builder Internal Structure
// ============================================================================

struct IRBuilder {
    IRModule* module;
    ASTProgram* current_program;
    IRFunction* current_function;
    const ASTFuncDecl* current_ast_function;
    IRBasicBlock* current_block;
    SymbolTable* symbols;
    VJModuleLoader* module_loader;  // Borrowed loader owned by the compilation session.
    Arena* semantic_type_arena;
    TypeContext* semantic_type_context;

    // In-progress semantic-to-IR conversions. A struct is inserted before its
    // fields are converted so pointer- and aggregate-recursive declarations
    // can point back to the same placeholder IR type.
    std::vector<std::pair<const Type*, IRType*>> metadata_type_cache;
    std::vector<std::tuple<const ASTEnumVariant*, const Type*, IRType*>> enum_payload_cache;
    std::unordered_map<std::string, size_t> reflection_export_indices;
    size_t reflection_export_capacity = 0;

    // Primitive IR types are immutable and have no builder-specific metadata.
    // Keep one instance per builder, mirroring V8's stable read-only roots,
    // so repeated semantic-to-IR conversions do not allocate duplicates.
    IRType* canonical_primitive_types[IR_TYPE_BYTES + 1]{};
    std::vector<std::pair<const Type*, IRType*>> nullable_type_cache;

    // An explicit alternate execution owner may consume one top-level function
    // (for example, Workflow IR). Keep it out of ordinary bytecode emission.
    std::string excluded_function_name;
    std::unordered_set<std::string> eager_function_names;
    bool lazy_function_bodies = false;
    // A transient lazy module is compiled only to satisfy one qualified
    // function lookup. Its imported implementation/support graph is already
    // authenticated by the owning loader and must not be recursively rebuilt
    // before the requested body can execute.
    bool transient_lazy_module = false;
    bool materializing_function_body = false;
    ASTDecl* lazy_materializing_declaration = nullptr;
    bool retain_module_for_lazy = false;

    // Loop context for break/continue
    IRBasicBlock* break_target;
    IRBasicBlock* continue_target;
    size_t break_defer_depth;
    size_t continue_defer_depth;

    // Defer statement tracking
    struct DeferEntry {
        ASTStmt* stmt;
        size_t block_depth;
    };
    std::vector<DeferEntry> defer_stack;

    CatchFinallyEntry catch_finally_stack[IR_SCOPE_STACK_MAX];
    size_t catch_finally_stack_top;

    // Current block depth (for defer scoping)
    size_t block_depth;

    // Symbol to IR value mapping
    struct SymbolValueEntry {
        const Symbol* symbol;
        IRValue* value;
    };
    std::vector<SymbolValueEntry> symbol_map;
    // Borrowed checked identities exist only during this lowering session.
    std::unordered_map<IRFunction*, std::vector<const Symbol*>> capture_bindings;

    // Local variable mapping (for pattern-bound variables without Symbol entries)
    struct LocalVarEntry {
        char* name;
        IRValue* value;
    };
    std::vector<LocalVarEntry> local_vars;

    // String literal pool
    struct StringPoolEntry {
        char* string;
        size_t length;
        IRValue* value;
    };
    std::vector<StringPoolEntry> string_pool;

    // Temporary name generation
    uint32_t next_temp_id;

    // Monotonic per-program phase marker for top-level IR build ordering.
    IRProgramPhase program_phase;

    std::vector<std::pair<const char*, IRModulePhase>> module_phases;

    // Source hydration replaces an interface-only module with an
    // implementation-owned AST and symbol table for IR construction. Lazy
    // body materialization must reuse that exact symbol table: semantic-pack
    // symbols have the same names but different identities and cannot resolve
    // the globals already registered in symbol_map.
    std::unordered_map<std::string, SymbolTable*> hydrated_module_symbols;

    struct LazyFunctionOwner {
        ASTDecl* declaration = nullptr;
        SymbolTable* symbols = nullptr;
        std::string module_path;
        std::string declared_name;
        std::string struct_name;
    };
    std::unordered_map<IRFunction*, LazyFunctionOwner> lazy_function_owners;

    // Imported module support compilation tracking for this build only.
    std::unordered_set<std::string> compiled_module_support_keys;

    // Function lookup is on the imported-call hot path. This cache avoids
    // repeatedly walking the module's linked function list for the same name.
    std::unordered_map<std::string, IRFunction*> compiled_function_lookup_cache;

    // Imported functions may traverse a cyclic module graph before their IR
    // function is registered. Track the stable link names currently expanding
    // so the second edge does not recursively rebuild the same closure.
    std::unordered_set<std::string> compiling_imported_function_keys;

    // When compiling imported-module support into the current program, this
    // tracks the original source module so internal function linkage names can
    // remain unique across module boundaries.
    const char* current_source_module_path;
    const char* root_source_module_path;
    // The split-module path is an ownership boundary.  Source-run lazy
    // materialization can outlive the stack frame that supplied the canonical
    // path, so the builder must own the string used to reconstruct qualified
    // function identities.
    std::string split_app_module_path_storage;

    struct PendingGlobalInit {
        IRValue* global;
        ASTExpr* initializer;
        SymbolTable* symbols;
    };
    std::vector<PendingGlobalInit> pending_global_inits;

    // Struct method context (for `this` resolution)
    const char* current_struct_name;  // Non-null when generating a struct method
    char current_inline_module_prefix[512];

    // Expression-statement calls should not materialize an unused result.
    bool discard_call_result;

    // Error handling
    bool has_error;
    char* error_message;

    // Opt-in product diagnostic counters. They are disabled once per builder
    // by default and never contribute to ReleaseFast benchmark runs unless an
    // explicit diagnostic environment variable is set.

    // When true, imported stdlib symbols are declared external and resolved from
    // a prebuilt native object (libvj_stdlib_native.o) at link time.
    bool use_prebuilt_stdlib_link;
    // When true, semantic-interface modules are implemented by an installed
    // bytecode aggregate rather than by source hydration in this IR unit.
    bool use_installed_bytecode_aggregate;
    bool emit_external_only;
    // When true, skip user main/__vj_init emission (prebuilt stdlib object bundle).
    bool bundle_object_mode;
    // When set, only this module path is codegen'd; stdlib and sibling app modules are external.
    const char* split_app_module_path;
    bool split_app_is_entry;

    // Split-module compilation owns private mutable symbol scopes per module.
    // AST and resolved Type payloads remain shared read-only.
    SymbolTable* worker_root_symbols;
    std::vector<std::pair<const VJModule*, SymbolTable*>> worker_module_symbols;

    // Scope watermark stack.
    // Pushed when entering a block/loop/if-let/match-arm scope, popped on exit.
    // Pop truncates symbol_map and local_vars back to their watermark counts,
    // ensuring variables introduced inside a scope cannot leak outside it.
    ScopeWatermarkEntry scope_stack[IR_SCOPE_STACK_MAX];
    size_t scope_stack_top;
};

// ============================================================================
// Forward Declarations
// ============================================================================

#define ir_builder_create ir_builder_create_impl
#define ir_builder_destroy ir_builder_destroy_impl
#define ir_builder_get_module ir_builder_get_module_impl
#define ir_builder_has_error ir_builder_has_error_impl
#define ir_builder_get_error ir_builder_get_error_impl
#define ir_builder_build_program ir_builder_build_program_impl
#define ir_builder_set_prebuilt_stdlib_link ir_builder_set_prebuilt_stdlib_link_impl
#define ir_builder_set_installed_bytecode_aggregate ir_builder_set_installed_bytecode_aggregate_impl
#define ir_builder_set_bundle_object_mode ir_builder_set_bundle_object_mode_impl
#define ir_builder_set_split_app_module ir_builder_set_split_app_module_impl
#define ir_builder_set_excluded_function ir_builder_set_excluded_function_impl
#define ir_builder_set_lazy_function_bodies ir_builder_set_lazy_function_bodies_impl
#define ir_builder_set_eager_function_names ir_builder_set_eager_function_names_impl
#define ir_builder_set_transient_lazy_module ir_builder_set_transient_lazy_module_impl
#define ir_builder_materialize_function_body ir_builder_materialize_function_body_impl
#define ir_builder_materialize_function_bodies ir_builder_materialize_function_bodies_impl
#define ir_builder_materialize_function_by_name ir_builder_materialize_function_by_name_impl
#define ir_builder_materialize_reachable_function_bodies ir_builder_materialize_reachable_function_bodies_impl
#define ir_builder_get_hydrated_module_symbols ir_builder_get_hydrated_module_symbols_impl
#define ir_module_path_is_prebuilt_stdlib ir_module_path_is_prebuilt_stdlib_impl
#define ir_builder_build_function ir_builder_build_function_impl
#define ir_builder_translate_stmt ir_builder_translate_stmt_impl
#define ir_builder_translate_expr ir_builder_translate_expr_impl
#define ir_builder_ast_type_to_ir ir_builder_ast_type_to_ir_impl
#define ir_builder_get_expr_type ir_builder_get_expr_type_impl

namespace vj::ir {

static void ir_builder_set_error(IRBuilder* builder, const char* format, ...);

static bool ir_borrowed_value_contains(const std::vector<IRValue*>& values,
                                       const IRValue* value) {
    return value != nullptr &&
           std::find(values.begin(), values.end(), value) != values.end();
}

static bool ir_borrowed_value_add(std::vector<IRValue*>& values, IRValue* value) {
    if (!value || ir_borrowed_value_contains(values, value)) {
        return false;
    }
    values.push_back(value);
    return true;
}

static bool ir_borrowed_pointer_is_local_storage(const IRValue* value) {
    if (!value || value->kind != IR_VALUE_REGISTER || !value->reg.def) {
        return false;
    }
    return value->reg.def->opcode == IR_ALLOCA;
}

static bool ir_borrowed_pointer_intrinsic_call(const IRInstruction* instruction) {
    if (!instruction || instruction->opcode != IR_CALL) {
        return false;
    }
    return instruction->call.effect == IR_CALL_EFFECT_HTTP_REQUEST_FRAME_READ ||
           instruction->call.effect == IR_CALL_EFFECT_HTTP_RESPONSE_TERMINAL;
}

static bool ir_builder_validate_borrowed_pointer_escapes(IRBuilder* builder,
                                                         IRFunction* function) {
    if (!builder || !function) {
        return false;
    }

    std::vector<IRValue*> borrowed_values;
    for (size_t index = 0; index < function->param_count; ++index) {
        IRValue* parameter = function->params[index];
        if (parameter && vj::IRTypeView{parameter->type}.is_pointer()) {
            borrowed_values.push_back(parameter);
        }
    }
    if (borrowed_values.empty()) {
        return true;
    }

    auto reject = [builder, function](const char* boundary) {
        const char* name = function->name ? function->name : "<anonymous>";
        ir_builder_set_error(builder,
                             "Borrowed pointer parameter cannot escape %s in %s",
                             boundary, name);
        return false;
    };

    if (function->is_async) {
        return reject("an await suspension");
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (IRBasicBlock* block = function->first_block; block; block = block->next) {
            for (IRInstruction* instruction = block->first_inst; instruction;
                 instruction = instruction->next) {
                auto is_borrowed = [&borrowed_values](IRValue* value) {
                    return ir_borrowed_value_contains(borrowed_values, value);
                };
                switch (instruction->opcode) {
                    case IR_LOAD:
                        if (instruction->operand_count > 0 &&
                            is_borrowed(instruction->operands[0])) {
                            changed |= ir_borrowed_value_add(borrowed_values,
                                                             instruction->result);
                        }
                        break;

                    case IR_STORE:
                        if (instruction->operand_count < 2 ||
                            !is_borrowed(instruction->operands[0])) {
                            break;
                        }
                        if (instruction->operands[1]->kind == IR_VALUE_GLOBAL) {
                            return reject("a global");
                        }
                        if (!ir_borrowed_pointer_is_local_storage(instruction->operands[1])) {
                            return reject("heap or aggregate storage");
                        }
                        changed |= ir_borrowed_value_add(borrowed_values,
                                                         instruction->operands[1]);
                        break;

                    case IR_COPY:
                    case IR_CAST:
                    case IR_GEP:
                    case IR_ADD:
                    case IR_SUB:
                    case IR_TRUNC:
                    case IR_ZEXT:
                    case IR_SEXT:
                        for (size_t operand_index = 0;
                             operand_index < instruction->operand_count; ++operand_index) {
                            if (is_borrowed(instruction->operands[operand_index])) {
                                changed |= ir_borrowed_value_add(borrowed_values,
                                                                 instruction->result);
                                break;
                            }
                        }
                        break;

                    case IR_PHI:
                        for (size_t value_index = 0;
                             value_index < instruction->phi.incoming_count; ++value_index) {
                            if (is_borrowed(instruction->phi.values[value_index])) {
                                changed |= ir_borrowed_value_add(borrowed_values,
                                                                 instruction->result);
                                break;
                            }
                        }
                        break;

                    case IR_RET:
                        if (instruction->operand_count > 0 &&
                            is_borrowed(instruction->operands[0])) {
                            return reject("a return value");
                        }
                        break;

                    case IR_STORE_CAPTURE:
                        if (instruction->operand_count > 1 &&
                            is_borrowed(instruction->operands[1])) {
                            return reject("a closure capture");
                        }
                        break;

                    case IR_CLOSURE:
                        for (size_t operand_index = 0;
                             operand_index < instruction->operand_count; ++operand_index) {
                            if (is_borrowed(instruction->operands[operand_index])) {
                                return reject("a closure");
                            }
                        }
                        break;

                    case IR_CALL:
                        for (IRValue* argument : std::span<IRValue* const>(
                                 instruction->call.args, instruction->call.arg_count)) {
                            if (is_borrowed(argument) &&
                                !ir_borrowed_pointer_intrinsic_call(instruction)) {
                                return reject("an unknown call");
                            }
                        }
                        break;

                    case IR_CALL_INTERFACE:
                        for (size_t operand_index = 0;
                             operand_index < instruction->operand_count; ++operand_index) {
                            if (is_borrowed(instruction->operands[operand_index])) {
                                return reject("an interface call");
                            }
                        }
                        break;

                    case IR_ARRAY_SET:
                    case IR_STRUCT_SET:
                        for (size_t operand_index = 0;
                             operand_index < instruction->operand_count; ++operand_index) {
                            if (is_borrowed(instruction->operands[operand_index])) {
                                return reject("an aggregate field");
                            }
                        }
                        break;

                    default:
                        break;
                }
            }
        }
    }
    return true;
}
static IRValue* ir_builder_get_symbol_value(IRBuilder* builder, const Symbol* symbol);
static void ir_builder_set_symbol_value(IRBuilder* builder, const Symbol* symbol, IRValue* value);
static IRValue* ir_builder_get_local_var(IRBuilder* builder, const char* name);
static void ir_builder_set_local_var(IRBuilder* builder, const char* name, IRValue* value);
static void ir_builder_push_scope(IRBuilder* builder);
static void ir_builder_pop_scope(IRBuilder* builder);
static IRValue* ir_builder_get_or_create_string(IRBuilder* builder, const char* str, size_t len);
static const char* ir_builder_gen_temp_name(IRBuilder* builder);
static const char* ir_builder_format_global_link_name(IRBuilder* builder, const char* module_key,
                                                      const char* base_name, char* scratch,
                                                      size_t scratch_size);
static IRValue* ir_builder_create_temp(IRBuilder* builder, IRType* type);
static IRValue* ir_builder_make_unit_variant(IRBuilder* builder,
                                             const Symbol* variant_sym);
static IRBasicBlock* ir_builder_create_block(IRBuilder* builder, const char* name);
static void ir_builder_set_insert_point(IRBuilder* builder, IRBasicBlock* block);
static bool ir_builder_block_has_terminator(IRBuilder* builder);
static void ir_builder_unlink_function(IRBuilder* builder, IRFunction* func);
static void ir_builder_set_program_phase(IRBuilder* builder, IRProgramPhase next_phase);
static void ir_builder_require_program_phase(const IRBuilder* builder,
                                             IRProgramPhase minimum_phase);

static IRModulePhase ir_builder_get_module_phase(const IRBuilder* builder, const VJModule* module);
static void ir_builder_set_module_phase(IRBuilder* builder, const VJModule* module,
                                        IRModulePhase next_phase);
static const char* ir_builder_format_function_link_name(IRBuilder* builder, const char* module_key,
                                                        const char* base_name, char* scratch,
                                                        size_t scratch_size);
static const char* ir_builder_get_symbol_function_link_name(IRBuilder* builder, const Symbol* sym,
                                                            const char* base_name, char* scratch,
                                                            size_t scratch_size);

// Statement translation helpers
static bool translate_block_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_expr_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_if_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_while_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_for_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_for_in_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_return_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_break_stmt(IRBuilder* builder, SymbolTable* symbols);
static bool translate_continue_stmt(IRBuilder* builder, SymbolTable* symbols);
static bool translate_decl_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_try_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_throw_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool translate_defer_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
static bool execute_and_pop_block_defers(IRBuilder* builder, size_t target_depth,
                                         SymbolTable* symbols);
static bool execute_and_pop_unwound_defers(IRBuilder* builder, size_t minimum_depth,
                                           SymbolTable* symbols);

// Expression translation helpers
static IRValue* translate_binary_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_cast_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* ir_builder_cast_value_to_struct(IRBuilder* builder, SymbolTable* symbols,
                                                IRValue* value, Type* target_type);
static Type* ir_builder_resolve_struct_field_type(IRBuilder* builder, Type* struct_type,
                                                  Type* field_type);
static size_t ir_builder_append_type_identity(Type* type, char* buffer, size_t capacity,
                                              size_t offset);
static IRValue* build_is_not_null(IRBuilder* builder, IRValue* value);
static IRValue* translate_null_coalesce_expr(IRBuilder* builder, ASTExpr* expr,
                                             SymbolTable* symbols);
static IRValue* translate_optional_member_expr(IRBuilder* builder, ASTExpr* expr,
                                                SymbolTable* symbols);
static IRValue* translate_member_access_on_value(IRBuilder* builder, IRValue* object,
                                                  const char* member_name, size_t member_length,
                                                  SymbolTable* symbols, ASTExpr* object_expr);
static IRValue* translate_unary_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_call_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_index_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_member_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);

static bool ir_union_common_field_layout(Type* union_type, const char* member_name,
                                         size_t member_length, size_t* field_index,
                                         Type** field_type) {
    if (!union_type || !member_name || !field_index || !field_type) return false;
    Type const* resolved = type_resolve(union_type);
    if (!resolved || vj::TypeView(resolved).kind() != vj::TypeKindEnum::Union) return false;
    auto const variants = vj::TypeView(resolved).union_variants();
    if (variants.empty()) return false;

    size_t common_index = 0;
    Type* common_type = nullptr;
    bool initialized = false;
    for (Type const* variant_value : variants) {
        Type* variant = type_resolve(const_cast<Type*>(variant_value));
        if (!variant || vj::TypeView(variant).kind() != vj::TypeKindEnum::Struct) return false;
        auto const fields = vj::TypeView(variant).struct_fields();
        size_t found_index = fields.size();
        Type* found_type = nullptr;
        for (size_t index = 0; index < fields.size(); ++index) {
            if (fields[index].name && fields[index].name_length == member_length &&
                strncmp(fields[index].name, member_name, member_length) == 0) {
                found_index = index;
                found_type = fields[index].type;
                break;
            }
        }
        if (found_index == fields.size()) return false;
        if (!initialized) {
            common_index = found_index;
            common_type = found_type;
            initialized = true;
        } else if (common_index != found_index) {
            // BC_O_GET uses one physical slot. Different layouts need an
            // explicit representation-aware lowering and must not be guessed.
            return false;
        }
    }
    *field_index = common_index;
    *field_type = common_type;
    return initialized;
}
static IRValue* translate_scope_access_expr(IRBuilder* builder, ASTExpr* expr,
                                            SymbolTable* symbols);
static IRValue* translate_identifier_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static bool ir_capture_value_belongs_to_function(const IRValue* value,
                                                  const IRFunction* function);
static IRValue* translate_assignment_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_destruct_assignment_expr(IRBuilder* builder, ASTExpr* expr,
                                                    SymbolTable* symbols);
static bool ir_builder_lambda_is_variadic(const ASTLambdaExpr* lambda);
static IRValue* materialize_aggregate_call_result(IRBuilder* builder, ASTExpr* expr,
                                                  IRValue* val, const char* slot_name);
static IRValue* translate_ternary_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_match_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols,
                                     bool discard_result = false);
static IRValue* translate_lambda_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_literal_expr(IRBuilder* builder, ASTExpr* expr);
static IRValue* translate_array_literal(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_struct_literal(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
static IRValue* translate_object_literal(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);

static IRValue* ir_builder_make_function_ref_from_symbol(IRBuilder* builder, SymbolTable* symbols,
                                                         const Symbol* func_sym, const char* module_key,
                                                         const char* fallback_name);
static Type* ir_builder_get_semantic_expr_type(IRBuilder* builder, ASTExpr* expr,
                                               SymbolTable* symbols);
static bool ir_predeclare_program_globals(IRBuilder* builder, ASTProgram* program,
                                          SymbolTable* symbols);

static Arena* ir_builder_comptime_arena(IRBuilder* builder) {
    if (!builder || !builder->module_loader) {
        return nullptr;
    }
    const char* module_path = builder->current_source_module_path
                                  ? builder->current_source_module_path
                                  : builder->root_source_module_path;
    if (!module_path) {
        return nullptr;
    }
    VJModule const* module = module_loader_get_ready_module(
        static_cast<VJModuleLoader*>(builder->module_loader), module_path);
    return module ? module->arena : nullptr;
}

static SymbolTable* ir_module_semantic_symbols_for_lookup(IRBuilder* builder,
                                                           const VJModule* module) {
    if (!module) {
        return nullptr;
    }
    SymbolTable* source = module_get_semantic_symbols_for_reuse_typed(module);
    if (!builder || !builder->split_app_module_path || !source) {
        return source;
    }

    if (module->resolved_path && builder->split_app_module_path &&
        strcmp(module->resolved_path, builder->split_app_module_path) == 0) {
        return builder->worker_root_symbols ? builder->worker_root_symbols : source;
    }

    for (const auto& entry : builder->worker_module_symbols) {
        if (entry.first == module) {
            return entry.second;
        }
    }

    SymbolTable* snapshot = symbol_table_clone_for_worker(source);
    if (!snapshot) {
        return source;
    }
    builder->worker_module_symbols.emplace_back(module, snapshot);
    return snapshot;
}

// An installed semantic-interface module intentionally has no IR-visible
// symbol table, so module_get_ast_for_reuse() rejects it. Its declaration-only
// AST is nevertheless the canonical input for publishing shared type/export
// identity. Keep this accessor metadata-only: callers must not use the
// returned interface AST to compile implementation bodies.
static ASTProgram* ir_module_ast_for_metadata(const VJModule* module) {
    if (!module) {
        return nullptr;
    }
    ASTProgram* ready = module_get_ast_for_reuse(module);
    if (ready) {
        return ready;
    }
    return module->semantic_interface_only ? module->ast : nullptr;
}

static bool ir_builder_is_identifier_named(const ASTExpr* expr, const char* name) {
    if (!expr || expr->type != EXPR_IDENTIFIER || !name) {
        return false;
    }

    size_t const expected_len = strlen(name);
    return expr->as.identifier.length == expected_len &&
           strncmp(expr->as.identifier.name, name, expected_len) == 0;
}

static bool ir_builder_is_std_array_member(SymbolTable* symbols, const ASTExpr* expr,
                                           const char* member_name) {
    if (!symbols || !expr || expr->type != EXPR_MEMBER || !member_name) return false;
    const ASTMemberExpr* member = &expr->as.member;
    if (!member->object || member->object->type != EXPR_IDENTIFIER) return false;
    size_t const member_length = strlen(member_name);
    if (member->member_length != member_length ||
        memcmp(member->member, member_name, member_length) != 0) {
        return false;
    }

    char alias[128];
    size_t const alias_length = member->object->as.identifier.length;
    if (alias_length >= sizeof(alias)) return false;
    memcpy(alias, member->object->as.identifier.name, alias_length);
    alias[alias_length] = '\0';
    Symbol const* module = symbol_table_lookup(symbols, alias);
    return (module != nullptr) && (module->module_path != nullptr) &&
           strcmp(module->module_path, "std.array") == 0;
}

static const char* ir_builder_std_dispatch_intrinsic(SymbolTable* symbols,
                                                     const ASTExpr* expr) {
    if (!symbols || !expr || expr->type != EXPR_MEMBER) return nullptr;
    const ASTMemberExpr* member = &expr->as.member;
    if (!member->object || member->object->type != EXPR_IDENTIFIER) return nullptr;

    char alias[128];
    size_t const alias_length = member->object->as.identifier.length;
    if (alias_length >= sizeof(alias)) return nullptr;
    memcpy(alias, member->object->as.identifier.name, alias_length);
    alias[alias_length] = '\0';
    Symbol const* module = symbol_table_lookup(symbols, alias);
    if (!module || !module->module_path || strcmp(module->module_path, "std.dispatch") != 0) {
        return nullptr;
    }

    constexpr const char* direct_prefix = "tryCall";
    constexpr const char* named_prefix = "tryNamedCall";
    size_t const direct_length = strlen(direct_prefix);
    size_t const named_length = strlen(named_prefix);
    if (member->member_length == strlen("tryCall2Direct") &&
        strcmp(member->member, "tryCall2Direct") == 0) {
        return "_call_fn2_direct";
    }
    if (member->member_length == strlen("tryCall3Direct") &&
        strcmp(member->member, "tryCall3Direct") == 0) {
        return "_call_fn3_direct";
    }
    if (member->member_length == direct_length + 1 &&
        memcmp(member->member, direct_prefix, direct_length) == 0 &&
        member->member[direct_length] >= '0' && member->member[direct_length] <= '7') {
        if (member->member[direct_length] == '2') return "_call_fn2";
        if (member->member[direct_length] == '3') return "_call_fn3";
        if (member->member[direct_length] == '4') return "_call_fn4";
        return "_call_fn";
    }
    if (member->member_length == named_length + 1 &&
        memcmp(member->member, named_prefix, named_length) == 0 &&
        member->member[named_length] >= '0' && member->member[named_length] <= '6') {
        return "_call_handler";
    }
    return nullptr;
}

static IRType* ir_builder_declared_array_type(IRBuilder* builder, IRType* element,
                                             int64_t declared_size) {
    if (!element) return nullptr;
    if (declared_size >= 0 && static_cast<uint64_t>(declared_size) > SIZE_MAX) {
        ir_builder_set_error(builder, "Declared array extent exceeds the target size limit");
        return nullptr;
    }
    auto* array = ir_type_create_array(element, declared_size >= 0
        ? static_cast<size_t>(declared_size) : 0);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (array) array->array.fixed_length = declared_size >= 0;
#endif
    return array;
}

static const char* ir_builder_ir_type_kind_name(IRTypeKind kind) {
    switch (kind) {
        case IR_TYPE_VOID: return "void";
        case IR_TYPE_I1: return "bool";
        case IR_TYPE_I8: return "i8";
        case IR_TYPE_I16: return "i16";
        case IR_TYPE_I32: return "i32";
        case IR_TYPE_I64: return "i64";
        case IR_TYPE_ANY: return "any";
        case IR_TYPE_F32: return "f32";
        case IR_TYPE_F64: return "f64";
        case IR_TYPE_PTR: return "ptr";
        case IR_TYPE_STRING: return "string";
        case IR_TYPE_ARRAY: return "array";
        case IR_TYPE_STRUCT: return "struct";
        case IR_TYPE_FUNCTION: return "function";
        case IR_TYPE_NULL: return "null";
        case IR_TYPE_NULLABLE: return "nullable";
        case IR_TYPE_BYTES: return "Bytes";
        case IR_TYPE_UNION: return "union";
        case IR_TYPE_TASK: return "task";
    }
    return "unknown";
}

static Type* ir_builder_specialize_builtin_call_type(IRBuilder* builder, ASTExpr* expr,
                                                     SymbolTable* symbols) {
    if (!builder || !expr || expr->type != EXPR_CALL) {
        return nullptr;
    }

    ASTCallExpr const* call = &expr->as.call;
    bool const returns_element = ir_builder_is_identifier_named(call->callee, "_array_get") ||
                                 ir_builder_is_identifier_named(call->callee, "_array_get_at") ||
                                 ir_builder_is_identifier_named(call->callee, "_array_pop") ||
                                 ir_builder_is_std_array_member(symbols, call->callee, "at") ||
                                 ir_builder_is_std_array_member(symbols, call->callee, "getAt") ||
                                 ir_builder_is_std_array_member(symbols, call->callee, "pop");
    bool const returns_array = ir_builder_is_identifier_named(call->callee, "_array_push") ||
                               ir_builder_is_identifier_named(call->callee, "_array_set") ||
                               ir_builder_is_identifier_named(call->callee, "_array_reverse") ||
                               ir_builder_is_identifier_named(call->callee, "_array_sort") ||
                               ir_builder_is_std_array_member(symbols, call->callee, "push") ||
                               ir_builder_is_std_array_member(symbols, call->callee, "set") ||
                               ir_builder_is_std_array_member(symbols, call->callee, "reverse") ||
                               ir_builder_is_std_array_member(symbols, call->callee, "sort");
    bool const returns_string_array =
        ir_builder_is_identifier_named(call->callee, "_string_split") ||
        ir_builder_is_identifier_named(call->callee, "_regex_find_all") ||
        ir_builder_is_identifier_named(call->callee, "_regex_split") ||
        ir_builder_is_identifier_named(call->callee, "_json_object_keys_value");

    if (!returns_element && !returns_array && !returns_string_array) {
        return nullptr;
    }

    if (returns_string_array) {
        Type* string_type = nullptr;
        bool owns_string_type = false;
        if (symbols) {
            Symbol const* string_sym = symbol_table_lookup(symbols, "string");
            if (string_sym && string_sym->type) {
                string_type = string_sym->type;
            }
        }
        if (!string_type) {
            string_type = static_cast<Type*>(vj_heap_calloc(1, sizeof(Type)));
            if (!string_type) {
                return nullptr;
            }
            string_type->kind = TYPE_STRING;
            owns_string_type = true;
        }

        Type* array_type = static_cast<Type*>(vj_heap_calloc(1, sizeof(Type)));
        if (!array_type) {
            if (owns_string_type) {
                vj_heap_free(string_type);
            }
            return nullptr;
        }
        array_type->kind = TYPE_ARRAY;
        array_type->as.array.element_type = string_type;
        array_type->as.array.size = -1;
        return array_type;
    }

    if (call->arg_count < 1 || !call->arguments[0]) {
        return nullptr;
    }

    Type* array_type = ir_builder_get_semantic_expr_type(builder, call->arguments[0], symbols);
    Type* resolved_array_type = type_resolve(array_type);
    if (!resolved_array_type ||
        vj::TypeView(resolved_array_type).kind() != vj::TypeKindEnum::Array) {
        return nullptr;
    }

    if (returns_array) {
        return resolved_array_type;
    }

    const TypeArray* array_info = vj::TypeView(resolved_array_type).as_array();
    Type* elem_type = array_info ? array_info->element_type : nullptr;
    if (!elem_type) {
        return nullptr;
    }

    Type* resolved_elem_type = type_resolve(elem_type);
    return resolved_elem_type ? resolved_elem_type : elem_type;
}

static bool ir_type_has_struct_field_metadata(IRType* type) {
    auto const type_view = vj::IRTypeView{type};
    return type_view.is_struct() && !type_view.struct_field_names().empty() &&
           !type_view.struct_fields().empty();
}

static bool ir_type_is_placeholder_for_inference(IRType* type) {
    return !type || vj::IRTypeView{type}.kind() == vj::IRTypeKindEnum::Any;
}

static bool ir_type_is_empty_struct(const IRType* type) {
    auto const type_view = vj::IRTypeView{type};
    return type_view.is_struct() && type_view.struct_fields().empty();
}

static bool type_is_placeholder_for_inference(Type* type) {
    if (!type) {
        return true;
    }
    Type const* resolved = type_resolve(type);
    if (!resolved) {
        return true;
    }
    const auto kind = vj::TypeView(resolved).kind();
    return kind == vj::TypeKindEnum::Any || kind == vj::TypeKindEnum::Object ||
           kind == vj::TypeKindEnum::Unknown || kind == vj::TypeKindEnum::Error;
}

static IRValue* ir_builder_refine_expr_result_type(IRBuilder* builder, ASTExpr* expr,
                                                   SymbolTable* symbols, IRValue* result) {
    if (!builder || !expr || !symbols || !result) {
        return result;
    }

    IRType* precise_type = ir_builder_get_expr_type(builder, expr, symbols);
    if (!precise_type) {
        return result;
    }
    // A concrete aggregate result from the call lowering is authoritative.
    // Imported namespace functions can still expose a stale semantic fallback
    // type, and replacing a struct result with that scalar fallback corrupts
    // native throw classification and field access.
    auto const result_type_view = vj::IRTypeView{result->type};
    auto const precise_type_view = vj::IRTypeView{precise_type};
    if (result_type_view && result_type_view.is_struct() && !precise_type_view.is_struct()) {
        return result;
    }

    // Semantic inference may still expose `any` or `unknown` for an expression
    // whose lowering has already established a concrete ABI type.  Do not let
    // that placeholder erase a concrete interface method result such as a
    // string pointer; the native backend must preserve the IR call contract.
    if (result_type_view && result_type_view.kind() != vj::IRTypeKindEnum::Any &&
        precise_type_view.kind() == vj::IRTypeKindEnum::Any) {
        return result;
    }

    bool should_refine = !result_type_view || result_type_view.kind() != precise_type_view.kind();
    if (!should_refine && precise_type_view.is_struct() &&
        !ir_type_has_struct_field_metadata(result->type) &&
        ir_type_has_struct_field_metadata(precise_type)) {
        should_refine = true;
    }

    if (!should_refine) {
        return result;
    }

    result->type = precise_type;
    if (result->reg.def) {
        result->reg.def->type = precise_type;
    }
    return result;
}

static bool type_has_struct_field_metadata(Type* type) {
    if (!type) {
        return false;
    }

    Type const* resolved = type_resolve(type);
    if (!resolved) {
        return false;
    }

    const auto resolved_view = vj::TypeView(resolved);
    if (resolved_view.kind() == vj::TypeKindEnum::Struct && !resolved_view.name().empty()) {
        return !resolved_view.struct_fields().empty();
    }

    const TypeAlias* alias_info = resolved_view.as_alias();
    if (alias_info && alias_info->aliased_type) {
        Type const* aliased = type_resolve(alias_info->aliased_type);
        const auto aliased_view = aliased ? vj::TypeView(aliased) : vj::TypeView(resolved);
        return aliased && aliased_view.kind() == vj::TypeKindEnum::Struct &&
               !aliased_view.struct_fields().empty();
    }

    return false;
}

static Type* ir_builder_try_get_imported_symbol_type(IRBuilder* builder, const Symbol* sym);
static void ir_track_module_reflection_types(IRBuilder* builder, ASTProgram* program,
                                             SymbolTable* symbols);
static std::string ir_reflection_export_key(const char* owner_module,
                                            const char* name,
                                            size_t name_length) {
    std::string key(owner_module ? owner_module : "");
    key.push_back('\0');
    if (name && name_length != 0) key.append(name, name_length);
    return key;
}

static void ir_index_existing_reflection_exports(IRBuilder* builder) {
    if (!builder || !builder->module ||
        builder->reflection_export_indices.size() ==
            builder->module->reflection_export_count) {
        return;
    }
    builder->reflection_export_indices.clear();
    builder->reflection_export_indices.reserve(
        builder->module->reflection_export_count);
    for (size_t index = 0; index < builder->module->reflection_export_count; ++index) {
        const IRReflectionExport& entry = builder->module->reflection_exports[index];
        if (!entry.name || !entry.owner_module_name) continue;
        builder->reflection_export_indices.emplace(
            ir_reflection_export_key(entry.owner_module_name, entry.name,
                                     strlen(entry.name)), index);
    }
    builder->reflection_export_capacity = std::max(
        builder->reflection_export_capacity,
        builder->module->reflection_export_count);
}

static size_t ir_find_reflection_export(IRBuilder* builder,
                                        const char* owner_module,
                                        const char* name,
                                        size_t name_length,
                                        std::string* key_out) {
    ir_index_existing_reflection_exports(builder);
    std::string key = ir_reflection_export_key(owner_module, name, name_length);
    const auto found = builder->reflection_export_indices.find(key);
    if (key_out) *key_out = std::move(key);
    return found == builder->reflection_export_indices.end()
        ? SIZE_MAX : found->second;
}

static IRReflectionExport* ir_append_reflection_export(
    IRBuilder* builder, const char* name,
    size_t name_length, std::string key) {
    if (!builder || !builder->module || !name) return nullptr;
    ir_index_existing_reflection_exports(builder);
    const size_t max_size = std::numeric_limits<size_t>::max();
    const size_t count = builder->module->reflection_export_count;
    if (count == max_size || name_length == max_size) return nullptr;
    const size_t required = count + 1;
    if (required > builder->reflection_export_capacity) {
        size_t capacity = 16;
        if (builder->reflection_export_capacity != 0) {
            capacity = builder->reflection_export_capacity > max_size / 2
                ? required
                : std::max<size_t>(16, builder->reflection_export_capacity * 2);
        }
        if (capacity < required ||
            capacity > max_size / sizeof(IRReflectionExport)) return nullptr;
        IRReflectionExport* grown = static_cast<IRReflectionExport*>(vj_heap_realloc(
            builder->module->reflection_exports, capacity * sizeof(IRReflectionExport)));
        if (!grown) return nullptr;
        builder->module->reflection_exports = grown;
        builder->reflection_export_capacity = capacity;
    }
    char* stored_name = static_cast<char*>(vj_heap_calloc(name_length + 1, 1));
    if (!stored_name) return nullptr;
    if (name_length != 0) memcpy(stored_name, name, name_length);

    const size_t index = count;
    IRReflectionExport* const entry = &builder->module->reflection_exports[index];
    memset(entry, 0, sizeof(*entry));
    entry->name = stored_name;
    builder->module->reflection_export_count = required;
    builder->reflection_export_indices.emplace(std::move(key), index);
    return entry;
}

static void ir_track_module_reflection_exports(IRBuilder* builder, VJModule* module,
                                               const SymbolTable* symbols, ASTProgram* program_override);

static Type* ir_builder_resolve_semantic_type_name(IRBuilder* builder, SymbolTable* symbols,
                                                   const char* name, size_t length);
static Type* ir_builder_resolve_semantic_type_expr(IRBuilder* builder, SymbolTable* symbols,
                                                   const ASTTypeExpr* type_expr);
static Type* ir_builder_resolve_imported_alias_target_type(IRBuilder* builder,
                                                           SymbolTable* symbols,
                                                           const ASTTypeExpr* declared_type);
static Type* ir_builder_resolve_unique_qualified_type_suffix(IRBuilder* builder,
                                                             SymbolTable* symbols,
                                                             const char* name, size_t length);

static Type* ir_builder_enrich_struct_type_metadata(IRBuilder* builder, SymbolTable* symbols,
                                                    Type* type) {
    if (!type) {
        return type;
    }

    Type* resolved = type_resolve(type);
    if (!resolved) {
        return type;
    }
    if (type_has_struct_field_metadata(resolved)) {
        return resolved;
    }

    const char* struct_name = type_struct_name(resolved);
    if (!struct_name || struct_name[0] == '\0') {
        return resolved;
    }

    const Symbol* type_sym = symbol_table_lookup(symbols, struct_name);
    if (!type_sym) {
        if (Scope const* global_scope = symbol_table_global_scope(symbols)) {
            type_sym = symbol_table_lookup_in_scope(global_scope, struct_name);
        }
    }
    if (!type_sym) {
        return resolved;
    }

    Type* imported_type = ir_builder_try_get_imported_symbol_type(builder, type_sym);
    if (imported_type && type_has_struct_field_metadata(imported_type)) {
        return imported_type;
    }
    if (type_sym->type && type_has_struct_field_metadata(type_sym->type)) {
        return type_sym->type;
    }

    Type* resolved_by_name = ir_builder_resolve_semantic_type_name(
        builder, symbols, struct_name, strlen(struct_name));
    if (resolved_by_name && type_has_struct_field_metadata(resolved_by_name)) {
        return resolved_by_name;
    }

    return resolved;
}

static Type* ir_builder_try_get_imported_symbol_type(IRBuilder* builder, const Symbol* sym) {
    if (!builder || !builder->module_loader || !sym || !sym->module_path || !sym->name) {
        return nullptr;
    }

    VJModule const* module = module_loader_resolve_imported_symbol_owner(
        (VJModuleLoader*)builder->module_loader, sym, builder->current_source_module_path, nullptr);
    SymbolTable const* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module);
    if (!module_symbols) {
        return nullptr;
    }

    const char* lookup_name =
        (sym->link_name && sym->link_name[0] != '\0') ? sym->link_name : sym->name;
    Symbol const* module_sym = symbol_table_lookup(module_symbols, lookup_name);
    if (!module_sym || !module_sym->type ||
        vj::TypeView(module_sym->type).kind() == vj::TypeKindEnum::Error) {
        return nullptr;
    }

    return module_sym->type;
}
static ASTVarDecl* ir_builder_get_symbol_variable_decl(const Symbol* sym);
static ASTStructDecl* ir_builder_get_symbol_struct_decl(const Symbol* sym);
static ASTDecl* ir_builder_get_symbol_decl(const Symbol* sym);
static const char* ir_builder_get_symbol_link_name(const Symbol* sym);
static bool ir_builder_decl_ptr_valid(const ASTDecl* decl);

// Instruction building helpers
static IRValue* build_binop(IRBuilder* builder, IROpcode op, IRValue* lhs, IRValue* rhs);
static IRValue* build_cmp(IRBuilder* builder, IROpcode op, IRValue* lhs, IRValue* rhs);
static IRValue* build_load(IRBuilder* builder, IRValue* ptr);
static void build_store(IRBuilder* builder, IRValue* value, IRValue* ptr);
static IRType* ir_builder_canonical_primitive_type(IRBuilder* builder, IRTypeKind kind);
static IRValue* build_alloca(IRBuilder* builder, IRType* type, const char* name);
static void build_jump(IRBuilder* builder, IRBasicBlock* target);
static void build_branch(IRBuilder* builder, IRValue* cond, IRBasicBlock* true_bb,
                         IRBasicBlock* false_bb);
static void build_return(IRBuilder* builder, IRValue* value);
static void build_return_void(IRBuilder* builder);
static void ir_finalize_async_call_boundaries(IRModule* module);
static IRValue* build_call(IRBuilder* builder, IRValue* func, IRValue** args, size_t arg_count,
                           bool discard_result);

// Utility functions
static IROpcode get_binop_opcode(ASTTokenKind op);
static IROpcode get_cmp_opcode(ASTTokenKind op);
static IROpcode get_unary_opcode(ASTTokenKind op);
static IRType* ir_builder_resolve_type_name(IRBuilder* builder, const char* name, size_t length);
static IRType* ir_builder_resolve_type_expr(IRBuilder* builder, const ASTTypeExpr* type_expr);
static IRType* ir_builder_resolve_func_type_expr(IRBuilder* builder, const ASTFuncDecl* func,
                                                  const ASTTypeExpr* type_expr);

static void ir_builder_restore_function_bindings(IRBuilder* builder, size_t saved_symbol_count,
                                                 size_t saved_local_count,
                                                 size_t saved_scope_stack_top);
static bool ir_func_decl_has_explicit_signature(const ASTFuncDecl* func_decl);
static bool ir_semantic_function_type_is_concrete(Type* type);
static const Symbol* ir_builder_lookup_function_symbol_for_decl(SymbolTable* symbols, ASTDecl* decl);
static ASTDecl* ir_decl_unwrap_export_declaration(ASTDecl* decl);
static const char* ir_builder_format_decl_link_name(IRBuilder* builder, SymbolTable* symbols,
                                                    ASTDecl* declaration, char* scratch,
                                                    size_t scratch_size);
static IRType* ir_builder_make_function_type_from_decl(IRBuilder* builder, ASTDecl* func_decl,
                                                       SymbolTable* decl_symbols,
                                                       const Symbol* func_sym);

static void ir_builder_restore_function_bindings(IRBuilder* builder, size_t saved_symbol_count,
                                                 size_t saved_local_count,
                                                 size_t saved_scope_stack_top) {
    if (!builder) {
        return;
    }

    if (saved_local_count < builder->local_vars.size()) {
        for (size_t i = saved_local_count; i < builder->local_vars.size(); i++) {
            vj_heap_free(builder->local_vars[i].name);
        }
        builder->local_vars.resize(saved_local_count);
    }

    builder->symbol_map.resize(std::min(saved_symbol_count, builder->symbol_map.size()));

    builder->scope_stack_top = std::min(builder->scope_stack_top, saved_scope_stack_top);
}

static bool ir_func_decl_has_explicit_signature(const ASTFuncDecl* func_decl) {
    if (!func_decl) {
        return false;
    }
    if (func_decl->return_type_expr ||
        (func_decl->return_type && func_decl->return_type_length > 0)) {
        return true;
    }
    for (size_t i = 0; i < func_decl->param_count; i++) {
        const ASTParam* param = &func_decl->params[i];
        if (param->type_expr || (param->type_name && param->type_name_length > 0)) {
            return true;
        }
    }
    return false;
}

static bool ir_semantic_function_type_is_concrete(Type* type) {
    if (!type) {
        return false;
    }

    Type const* resolved = type_resolve(type);
    const vj::TypeView resolved_view = resolved ? vj::TypeView(resolved) : vj::TypeView(type);
    const TypeFunction* function_info =
        resolved && resolved_view.kind() == vj::TypeKindEnum::Function
            ? resolved_view.as_function()
            : nullptr;
    if (!function_info) {
        return false;
    }

    if (!function_info->return_type) {
        return false;
    }

    Type const* return_type = type_resolve(function_info->return_type);
    if (!return_type || vj::TypeView(return_type).kind() == vj::TypeKindEnum::Any ||
        vj::TypeView(return_type).kind() == vj::TypeKindEnum::Unknown ||
        vj::TypeView(return_type).kind() == vj::TypeKindEnum::Error) {
        return false;
    }

    if (function_info->param_count > 0 && !function_info->param_types) {
        return false;
    }

    for (size_t i = 0; i < function_info->param_count; i++) {
        Type* param_type = function_info->param_types[i];
        if (!param_type) {
            return false;
        }
        Type const* resolved_param = type_resolve(param_type);
        if (!resolved_param || vj::TypeView(resolved_param).kind() == vj::TypeKindEnum::Any ||
            vj::TypeView(resolved_param).kind() == vj::TypeKindEnum::Unknown ||
            vj::TypeView(resolved_param).kind() == vj::TypeKindEnum::Error) {
            return false;
        }
    }

    return true;
}

static const Symbol* ir_builder_lookup_function_symbol_for_decl(SymbolTable* symbols, ASTDecl* decl) {
    if (!symbols || !decl || decl->type != DECL_FUNCTION) {
        return nullptr;
    }

    ASTFuncDecl const* func = &decl->as.func;
    if (!func->name || func->name_length == 0) {
        return nullptr;
    }

    char name_buf[256];
    size_t const copy_len =
        func->name_length < sizeof(name_buf) - 1 ? func->name_length : sizeof(name_buf) - 1;
    memcpy(name_buf, func->name, copy_len);
    name_buf[copy_len] = '\0';

    const Symbol* sym = symbol_table_lookup(symbols, name_buf);
    if (sym && sym->kind == SYMBOL_FUNCTION) {
        ASTDecl* wanted = ir_decl_unwrap_export_declaration(decl);
        for (const Symbol* candidate = sym; candidate;
             candidate = symbol_table_overload_next(candidate)) {
            ASTDecl* candidate_decl = ir_decl_unwrap_export_declaration(
                candidate->declaration);
            if (candidate_decl == wanted) return candidate;
        }
        return sym;
    }

    Scope const* global_scope = symbol_table_global_scope(symbols);
    if (!global_scope) {
        return nullptr;
    }

    sym = symbol_table_lookup_in_scope(global_scope, name_buf);
    if (sym && sym->kind == SYMBOL_FUNCTION) {
        return sym;
    }

    struct FunctionDeclLookup {
        ASTDecl* declaration;
        const Symbol* match;
    } lookup = {decl, nullptr};
    vj::semantic::symbol_table_foreach(
        symbols,
        [&lookup](const Symbol* candidate) {
            auto* state = &lookup;
            if (!state || state->match || !candidate || candidate->kind != SYMBOL_FUNCTION ||
                candidate->declaration != state->declaration) {
                return;
            }
            state->match = candidate;
        });
    return lookup.match;
}

static IRType* ir_builder_make_function_type_from_decl(IRBuilder* builder, ASTDecl* func_decl,
                                                       SymbolTable* decl_symbols,
                                                       const Symbol* func_sym) {
    if (!builder || !func_decl || func_decl->type != DECL_FUNCTION) {
        return nullptr;
    }

    ASTFuncDecl const* func = &func_decl->as.func;
    const char* saved_source_module_path = builder->current_source_module_path;
    SymbolTable* saved_builder_symbols = builder->symbols;
    if (decl_symbols) {
        builder->symbols = decl_symbols;
    }
    if (func_sym && (func_sym->flags & SYMBOL_FLAG_IMPORTED) && func_sym->module_path &&
        func_sym->module_path[0] != '\0') {
        const char* imported_owner_path = func_sym->module_path;
        if (builder->module_loader) {
            VJModule const* owner_module = module_loader_resolve_imported_symbol_owner(
                (VJModuleLoader*)builder->module_loader, func_sym, saved_source_module_path,
                nullptr);
            if (owner_module && owner_module->resolved_path && owner_module->resolved_path[0] != '\0') {
                imported_owner_path = owner_module->resolved_path;
            }
        }
        builder->current_source_module_path = imported_owner_path;
    }

    IRType* return_ir_type = nullptr;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    Type const* checked_signature = func_sym ? type_resolve(func_sym->type) : nullptr;
    if (checked_signature && vj::TypeView(checked_signature).as_function()) {
        // Semantic checking owns the signature, including nested arrays and
        // module-local nominal types. Do not reconstruct it from source text.
        return_ir_type = ir_builder_ast_type_to_ir(
            builder, checked_signature->as.function.return_type);
    } else
#endif
    if (func->return_type_expr) {
        IRType* resolved_return =
            ir_builder_resolve_func_type_expr(builder, func, func->return_type_expr);
        if (resolved_return) {
            return_ir_type = resolved_return;
        }
    } else if (func->return_type && func->return_type_length > 0) {
        return_ir_type =
            ir_builder_resolve_type_name(builder, func->return_type, func->return_type_length);
    } else if (func_sym && ir_semantic_function_type_is_concrete(func_sym->type)) {
        Type const* resolved_func_type = type_resolve(func_sym->type);
        const TypeFunction* function_info =
            resolved_func_type ? vj::TypeView(resolved_func_type).as_function() : nullptr;
        IRType* inferred_return =
            function_info ? ir_builder_ast_type_to_ir(builder, function_info->return_type) : nullptr;
        if (inferred_return) {
            return_ir_type = inferred_return;
        }
    }

    if (!return_ir_type) return_ir_type = ir_type_create_primitive(IR_TYPE_VOID);

    // A named return type may be a function alias. If textual signature
    // recovery cannot resolve that alias through the active symbol table and
    // falls back to the dynamic ABI, prefer the concrete semantic function
    // signature already attached to the declaration symbol.
    auto const return_ir_type_view = vj::IRTypeView{return_ir_type};
    if (return_ir_type_view && return_ir_type_view.kind() == vj::IRTypeKindEnum::Any && func_sym &&
        ir_semantic_function_type_is_concrete(func_sym->type)) {
        Type const* resolved_func_type = type_resolve(func_sym->type);
        const TypeFunction* function_info =
            resolved_func_type ? vj::TypeView(resolved_func_type).as_function() : nullptr;
        IRType* semantic_return =
            function_info ? ir_builder_ast_type_to_ir(builder, function_info->return_type) : nullptr;
        if (semantic_return && vj::IRTypeView{semantic_return}.kind() !=
                                   vj::IRTypeKindEnum::Any) {
            return_ir_type = semantic_return;
        }
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (func->is_async) {
        const Type* checked = func_sym ? type_resolve(func_sym->type) : nullptr;
        const TypeFunction* signature = checked ? vj::TypeView(checked).as_function() : nullptr;
        IRType* callable_result = signature
            ? ir_builder_ast_type_to_ir(builder, signature->return_type) : nullptr;
        if (!callable_result || callable_result->kind != IR_TYPE_TASK ||
            !callable_result->task_result) {
            ir_builder_set_error(builder, "Async signature requires a checked Task completion type");
            builder->current_source_module_path = saved_source_module_path;
            builder->symbols = saved_builder_symbols;
            return nullptr;
        }
        return_ir_type = callable_result;
    }
#endif

    IRType** param_ir_types = nullptr;
    size_t param_count = func->param_count;
    if (param_count > 0) {
        param_ir_types = static_cast<IRType**>(vj_heap_calloc(param_count, sizeof(IRType*)));
        if (param_ir_types) {
            for (size_t i = 0; i < param_count; i++) {
                ASTParam const* param = &func->params[i];
                IRType* param_ir = nullptr;
                // Prefer the parameter's spelled type. Looking up the bare
                // parameter name in the module symbol table can collide with
                // exported functions of the same name (e.g. param `enabled`
                // vs export `enabled(app, key)`), which wrongly turns bool
                // params into function types at imported call sites.
                if (param->type_expr) {
                    param_ir = ir_builder_resolve_func_type_expr(builder, func, param->type_expr);
                }
                if (!param_ir && param->type_name && param->type_name_length > 0) {
                    param_ir = ir_builder_resolve_type_name(builder, param->type_name,
                                                            param->type_name_length);
                }
                if (!param_ir && param->name && param->name_length > 0 && decl_symbols) {
                    char param_name_buf[256];
                    size_t const copy_len = param->name_length < sizeof(param_name_buf) - 1
                                                ? param->name_length
                                                : sizeof(param_name_buf) - 1;
                    memcpy(param_name_buf, param->name, copy_len);
                    param_name_buf[copy_len] = '\0';
                    Symbol const* param_sym = symbol_table_lookup(decl_symbols, param_name_buf);
                    if (param_sym && param_sym->type &&
                        (param_sym->kind == SYMBOL_VARIABLE ||
                         param_sym->kind == SYMBOL_PARAMETER)) {
                        param_ir = ir_builder_ast_type_to_ir(builder, param_sym->type);
                    }
                }
                if (!param_ir) {
                    param_ir = ir_type_create_primitive(IR_TYPE_PTR);
                }
                param_ir_types[i] = param_ir;
            }
        } else {
            param_count = 0;
        }
    }

    IRType* func_type =
        ir_type_create_function_ex(return_ir_type, param_ir_types, param_count, func->is_variadic);
    builder->current_source_module_path = saved_source_module_path;
    builder->symbols = saved_builder_symbols;
    return func_type;
}

static Type* ir_builder_resolve_semantic_type_symbol(IRBuilder* builder, SymbolTable* symbols,
                                                     const Symbol* sym, int depth) {
    if (!builder || !symbols || !sym || depth > 8) {
        return nullptr;
    }

    Type* best_type = sym->type;
    Type* imported_type = ir_builder_try_get_imported_symbol_type(builder, sym);
    if (imported_type && sym->kind == SYMBOL_TYPE_ALIAS) {
        ASTDecl const* alias_decl = ir_builder_get_symbol_decl(sym);
        if (alias_decl && alias_decl->type == DECL_TYPE_ALIAS &&
            alias_decl->as.type_alias.aliased_type) {
            Type* imported_alias_target = ir_builder_resolve_imported_alias_target_type(
                builder, symbols, alias_decl->as.type_alias.aliased_type);
            if (imported_alias_target) {
                imported_type = imported_alias_target;
            }
        }
    }
    if (imported_type) {
        Type const* resolved_imported = type_resolve(imported_type);
        Type const* resolved_best = type_resolve(best_type);
        bool const imported_is_concrete =
            resolved_imported != nullptr &&
            vj::TypeView(resolved_imported).kind() != vj::TypeKindEnum::Error &&
            vj::TypeView(resolved_imported).kind() != vj::TypeKindEnum::Unknown &&
            vj::TypeView(resolved_imported).kind() != vj::TypeKindEnum::Any;
        bool const best_is_unresolved =
            resolved_best == nullptr ||
            vj::TypeView(resolved_best).kind() == vj::TypeKindEnum::Error ||
            vj::TypeView(resolved_best).kind() == vj::TypeKindEnum::Unknown ||
            vj::TypeView(resolved_best).kind() == vj::TypeKindEnum::Alias;
        bool const prefer_imported_type =
            sym->kind != SYMBOL_INTERFACE && imported_is_concrete &&
            (best_is_unresolved ||
             (vj::TypeView(resolved_imported).kind() == vj::TypeKindEnum::Struct &&
              (vj::TypeView(resolved_best).kind() != vj::TypeKindEnum::Struct ||
               (type_has_struct_field_metadata(imported_type) &&
                !type_has_struct_field_metadata(best_type)))));
        if (prefer_imported_type) {
            best_type = imported_type;
        }
    }

    Type* resolved_best_type = type_resolve(best_type);
    if (resolved_best_type && vj::TypeView(resolved_best_type).kind() != vj::TypeKindEnum::Error &&
        vj::TypeView(resolved_best_type).kind() != vj::TypeKindEnum::Alias) {
        return resolved_best_type;
    }

    ASTDecl const* decl = ir_builder_get_symbol_decl(sym);
    if (!decl || decl->type != DECL_TYPE_ALIAS) {
        return resolved_best_type;
    }

    ASTTypeAliasDecl const* alias_decl = &decl->as.type_alias;
    if (!alias_decl->aliased_type ||
        (alias_decl->aliased_type->kind != AST_TYPE_NAMED &&
         alias_decl->aliased_type->kind != AST_TYPE_PRIMITIVE)) {
        return resolved_best_type;
    }

    const char* alias_name = alias_decl->aliased_type->as.named.name;
    size_t const alias_name_len = alias_decl->aliased_type->as.named.length;
    if (!alias_name || alias_name_len == 0 || !sym->name) {
        return resolved_best_type;
    }
    size_t const sym_name_len = strlen(sym->name);
    if (alias_name_len == sym_name_len && strncmp(alias_name, sym->name, alias_name_len) == 0) {
        return resolved_best_type;
    }

    return ir_builder_resolve_semantic_type_name(builder, symbols, alias_name, alias_name_len);
}

static Type* ir_builder_resolve_semantic_type_expr(IRBuilder* builder, SymbolTable* symbols,
                                                   const ASTTypeExpr* type_expr) {
    if (!builder || !symbols || !type_expr) return nullptr;
    if (type_expr->kind == AST_TYPE_NAMED) {
        return ir_builder_resolve_semantic_type_name(builder, symbols, type_expr->as.named.name,
                                                     type_expr->as.named.length);
    }
    if (type_expr->kind != AST_TYPE_APPLIED || !type_expr->as.applied.base) return nullptr;

    Type* base = ir_builder_resolve_semantic_type_expr(builder, symbols,
                                                       type_expr->as.applied.base);
    if (!base) return nullptr;

    if (!builder->semantic_type_context) {
        builder->semantic_type_arena = arena_create(static_cast<size_t>(64) * 1024);
        if (!builder->semantic_type_arena) return nullptr;
        builder->semantic_type_context = static_cast<TypeContext*>(
            arena_alloc(builder->semantic_type_arena, sizeof(TypeContext)));
        if (!builder->semantic_type_context ||
            !type_context_init(builder->semantic_type_context, builder->semantic_type_arena)) {
            return nullptr;
        }
    }

    size_t const arg_count = type_expr->as.applied.arg_count;
    std::vector<Type*> args(arg_count);
    for (size_t i = 0; i < arg_count; ++i) {
        args[i] = ir_builder_resolve_semantic_type_expr(
            builder, symbols, type_expr->as.applied.type_args[i]);
        if (!args[i]) return nullptr;
    }
    Type* instantiated = vj::semantic::type_instantiate(
        builder->semantic_type_context, base, std::span<Type* const>(args));
    return instantiated && vj::TypeView(instantiated).kind() != vj::TypeKindEnum::Error
               ? instantiated
               : nullptr;
}

static Type* ir_builder_resolve_semantic_type_name(IRBuilder* builder, SymbolTable* symbols,
                                                   const char* name, size_t length) {
    if (!builder || !symbols || !name || length == 0) {
        return nullptr;
    }

    char type_name_buf[256];
    size_t const copy_len = length < sizeof(type_name_buf) - 1 ? length : sizeof(type_name_buf) - 1;
    memcpy(type_name_buf, name, copy_len);
    type_name_buf[copy_len] = '\0';

    const Symbol* sym = symbol_table_lookup(symbols, type_name_buf);
    if (!sym && memchr(type_name_buf, '.', copy_len)) {
        char canonical_name[256];
        size_t canonical_length = 0;
        for (size_t i = 0; i < copy_len && canonical_length + 2 < sizeof(canonical_name); ++i) {
            if (type_name_buf[i] == '.') {
                canonical_name[canonical_length++] = ':';
                canonical_name[canonical_length++] = ':';
            } else {
                canonical_name[canonical_length++] = type_name_buf[i];
            }
        }
        canonical_name[canonical_length] = '\0';
        sym = symbol_table_lookup(symbols, canonical_name);
    }
    if (!sym) {
        return nullptr;
    }
    return ir_builder_resolve_semantic_type_symbol(builder, symbols, sym, 0);
}

static Type* ir_builder_resolve_unique_qualified_type_suffix(IRBuilder* builder,
                                                             SymbolTable* symbols,
                                                             const char* name, size_t length) {
    if (!builder || !symbols || !name || length == 0) {
        return nullptr;
    }

    struct SuffixLookup {
        const char* name;
        size_t length;
        const Symbol* match;
        bool ambiguous;
    } lookup = {name, length, nullptr, false};
    vj::semantic::symbol_table_foreach(
        symbols,
        [&lookup](const Symbol* candidate) {
            auto* state = &lookup;
            if (!state || state->ambiguous || !candidate || !candidate->name ||
                (candidate->flags & SYMBOL_FLAG_IMPORTED) ||
                (candidate->kind != SYMBOL_STRUCT && candidate->kind != SYMBOL_TYPE)) {
                return;
            }
            const char* separator = strrchr(candidate->name, ':');
            if (!separator || separator <= candidate->name || separator[-1] != ':' ||
                strlen(separator + 1) != state->length ||
                memcmp(separator + 1, state->name, state->length) != 0) {
                return;
            }
            if (state->match && state->match != candidate) {
                state->ambiguous = true;
                return;
            }
            state->match = candidate;
        });

    return !lookup.ambiguous && lookup.match
               ? ir_builder_resolve_semantic_type_symbol(builder, symbols, lookup.match, 0)
               : nullptr;
}

// ============================================================================
// Builder Construction & Destruction
// ============================================================================

IRBuilder* ir_builder_create(const char* module_name) {
    // IRBuilder owns C++ containers; construct the object normally instead of
    // treating it as a zeroed C aggregate. Worker compilation makes this UB
    // observable because vector mutations happen on a different thread.
    IRBuilder* builder = new (std::nothrow) IRBuilder{};
    if (!builder) {
        return nullptr;
    }

    builder->module = ir_module_create(module_name);
    if (!builder->module) {
        delete builder;
        return nullptr;
    }

    // Initialize symbol map
    builder->symbol_map.reserve(128);

    // Initialize local vars map (for pattern-bound variables)
    builder->local_vars.reserve(16);

    // Initialize defer stack
    builder->defer_stack.reserve(8);
    builder->catch_finally_stack_top = 0;
    builder->block_depth = 0;

    // Initialize string pool
    builder->string_pool.reserve(32);

    builder->module_phases.reserve(16);
    builder->metadata_type_cache.reserve(256);
    builder->nullable_type_cache.reserve(64);

    builder->next_temp_id = 0;
    builder->program_phase = IR_PROGRAM_PHASE_IDLE;
    builder->module_loader = nullptr;
    builder->semantic_type_arena = nullptr;
    builder->semantic_type_context = nullptr;
    builder->worker_root_symbols = nullptr;
    builder->has_error = false;
    builder->error_message = nullptr;
    return builder;
}

void ir_builder_destroy(IRBuilder* builder) {
    if (!builder) {
        return;
    }

    // Module ownership transferred to caller via ir_builder_get_module
    if (builder->module) {
        ir_module_destroy(builder->module);
    }

    // Cleanup local vars
    for (const auto& entry : builder->local_vars) {
        vj_heap_free(entry.name);
    }

    for (const auto& entry : builder->string_pool) {
        vj_heap_free(entry.string);
    }
    if (builder->semantic_type_arena) {
        arena_destroy(builder->semantic_type_arena);
        builder->semantic_type_arena = nullptr;
        builder->semantic_type_context = nullptr;
    }

    for (auto& entry : builder->worker_module_symbols) {
        if (entry.second && entry.second != builder->worker_root_symbols) {
            symbol_table_destroy(entry.second);
        }
    }
    builder->worker_module_symbols.clear();
    if (builder->worker_root_symbols) {
        symbol_table_destroy(builder->worker_root_symbols);
        builder->worker_root_symbols = nullptr;
    }

    vj_heap_free(builder->error_message);
    delete builder;
}

bool ir_module_path_is_prebuilt_stdlib(const char* path) {
    if (!path || path[0] == '\0') {
        return false;
    }
    if (strstr(path, "/stdlib/") != nullptr || strstr(path, "\\stdlib\\") != nullptr) {
        return true;
    }
    return strncmp(path, "stdlib/", 7) == 0 || strncmp(path, "stdlib\\", 7) == 0;
}

void ir_builder_set_prebuilt_stdlib_link(IRBuilder* builder, bool enabled) {
    if (builder) {
        builder->use_prebuilt_stdlib_link = enabled;
    }
}

void ir_builder_set_installed_bytecode_aggregate(IRBuilder* builder, bool enabled) {
    if (builder) {
        builder->use_installed_bytecode_aggregate = enabled;
    }
}

void ir_builder_set_bundle_object_mode(IRBuilder* builder, bool enabled) {
    if (builder) {
        builder->bundle_object_mode = enabled;
    }
}

void ir_builder_set_split_app_module(IRBuilder* builder, const char* own_module_path,
                                     bool is_entry) {
    if (builder) {
        builder->split_app_module_path_storage = own_module_path ? own_module_path : "";
        builder->split_app_module_path = builder->split_app_module_path_storage.empty()
                                             ? nullptr
                                             : builder->split_app_module_path_storage.c_str();
        builder->split_app_is_entry = is_entry;
        builder->current_source_module_path = builder->split_app_module_path;
    }
}

IRModule* ir_builder_get_module(IRBuilder* builder) {
    if (!builder) {
        return nullptr;
    }
    IRModule* module = builder->module;
    if (builder->retain_module_for_lazy) {
        return module;
    }
    builder->module = nullptr;  // Transfer ownership
    return module;
}

bool ir_builder_has_error(IRBuilder* builder) {
    return (builder != nullptr) && builder->has_error;
}

const char* ir_builder_get_error(IRBuilder* builder) {
    return builder ? builder->error_message : "Invalid builder";
}

static void ir_builder_set_error(IRBuilder* builder, const char* format, ...) { // NOLINT(cert-dcl50-cpp): error formatting is intentionally printf-compatible.
    if (!builder) {
        return;
    }

    builder->has_error = true;
    vj_heap_free(builder->error_message);

    char buffer[512];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    builder->error_message = vj_heap_strdup(buffer);
}

static void ir_builder_set_program_phase(IRBuilder* builder, IRProgramPhase next_phase) {
    if (!builder) {
        return;
    }
    assert(next_phase >= builder->program_phase &&
           "IR program phase regressed; top-level build ordering is invalid");
    builder->program_phase = next_phase;
}

static void ir_builder_require_program_phase(const IRBuilder* builder,
                                             IRProgramPhase minimum_phase) {
    (void)minimum_phase;
    if (!builder) {
        return;
    }
    assert(builder->program_phase >= minimum_phase &&
           "IR program phase requirement violated");
}

static const char* ir_module_phase_key(const VJModule* module) {
    if (!module) {
        return nullptr;
    }
    return module->resolved_path ? module->resolved_path : module->path;
}

static VJCanonicalModulePhase ir_builder_module_phase_to_canonical(IRModulePhase phase) {
    switch (phase) {
        case IR_MODULE_PHASE_GLOBALS:
            return MODULE_CANONICAL_PHASE_IR_GLOBALS;
        case IR_MODULE_PHASE_LOCAL_HELPERS:
            return MODULE_CANONICAL_PHASE_IR_LOCAL_HELPERS;
        case IR_MODULE_PHASE_EXPORTED_FUNCTIONS:
            return MODULE_CANONICAL_PHASE_IR_EXPORTED_FUNCTIONS;
        case IR_MODULE_PHASE_ENTRY_POINTS:
            return MODULE_CANONICAL_PHASE_IR_ENTRY_POINTS;
        case IR_MODULE_PHASE_NONE:
        default:
            return MODULE_CANONICAL_PHASE_LOADER_FINALIZE;
    }
}

static IRModulePhase ir_builder_get_module_phase(const IRBuilder* builder,
                                                 const VJModule* module) {
    if (!builder) {
        return IR_MODULE_PHASE_NONE;
    }
    const char* key = ir_module_phase_key(module);
    if (!key) {
        return IR_MODULE_PHASE_NONE;
    }
    for (const auto& entry : builder->module_phases) {
        if (entry.first && strcmp(entry.first, key) == 0) {
            return entry.second;
        }
    }
    return IR_MODULE_PHASE_NONE;
}

static void ir_builder_set_module_phase(IRBuilder* builder, const VJModule* module,
                                        IRModulePhase next_phase) {
    if (!builder) {
        return;
    }
    const char* key = ir_module_phase_key(module);
    if (!key) {
        return;
    }

    for (auto& entry : builder->module_phases) {
        if (entry.first && strcmp(entry.first, key) == 0) {
            assert(module_canonical_phase_is_ordered(
                       ir_builder_module_phase_to_canonical(entry.second),
                       ir_builder_module_phase_to_canonical(next_phase)) &&
                   "Canonical module phase table regressed; imported module ordering is invalid");
            entry.second = next_phase;
            return;
        }
    }

    builder->module_phases.emplace_back(key, next_phase);
}

// ============================================================================
// Program-Level Translation
// ============================================================================

// Helper struct for iterating imported functions
struct ImportedFuncContext {
    IRBuilder* builder;
    SymbolTable* symbols;
    VJModuleLoader* module_loader;  // Borrowed loader owned by the compilation session.
};

struct ImportedFuncEntry {
    const Symbol* sym;
};

struct ImportedWorkItem {
    const Symbol* sym;
};

static bool imported_module_already_scheduled(const std::vector<VJModule*>& scheduled,
                                              VJModule* module) {
    return std::any_of(scheduled.begin(), scheduled.end(), [module](VJModule* existing) {
        return existing == module;
    });
}

static bool imported_function_already_scheduled(const std::vector<std::string>& scheduled,
                                                const std::string& key) {
    return std::any_of(scheduled.begin(), scheduled.end(), [&key](const std::string& existing) {
        return existing == key;
    });
}

static bool ir_module_support_already_compiled(IRBuilder* builder, const VJModule* mod) {
    if (!builder || !mod) return false;
    const char* key = mod->resolved_path ? mod->resolved_path : mod->path;
    if (!key) return false;
    return builder->compiled_module_support_keys.find(key) !=
           builder->compiled_module_support_keys.end();
}

static bool ir_module_support_trace_enabled(void) {
    const char* value = vj_platform_getenv("VJ_IR_MODULE_TRACE");
    return (value != nullptr) && value[0] != '\0' && strcmp(value, "0") != 0;
}

static void ir_trace_module_support(const char* event, const VJModule* module) {
    if (!ir_module_support_trace_enabled()) {
        return;
    }

    const char* trace_path = vj_platform_getenv("VJ_IR_MODULE_TRACE_FILE");
    FILE* output = trace_path && trace_path[0] != '\0' ? fopen(trace_path, "a") : stderr;
    if (!output) {
        output = stderr;
    }
    fprintf(output, "[vj ir] module-support.%s: %s\n", event,
            module && module->resolved_path ? module->resolved_path : "<unknown>");
    fflush(output);
    if (output != stderr) {
        fclose(output);
    }
}

static void ir_trace_program_phase(const char* phase,
                                   std::chrono::steady_clock::time_point started) {
    const char* trace_path = vj_platform_getenv("VJ_IR_PHASE_TRACE_FILE");
    if (!trace_path || trace_path[0] == '\0' || !phase) {
        return;
    }
    FILE* output = fopen(trace_path, "a");
    if (!output) {
        return;
    }
    const double elapsed_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - started).count();
    fprintf(output, "%s\t%.3f\n", phase, elapsed_ms);
    fclose(output);
}

struct IRFunctionProfileRecord {
    std::string module_path;
    std::string function_name;
    std::string kind;
    uint64_t inclusive_microseconds;
    uint64_t inclusive_nanoseconds;
};

struct IRBindingProfile {
    uint64_t calls = 0, comparisons = 0, nanoseconds = 0;
};
struct IRNodeProfile {
    uint64_t calls = 0, self_nanoseconds = 0;
};
class IRNodeProfileScope;

struct IRFunctionProfileState {
    std::string output_path;
    std::string type_output_path;
    std::vector<IRFunctionProfileRecord> records;
    size_t nested_program_depth = 0;
    bool enabled = false;
    uint64_t type_registration_calls = 0;
    uint64_t type_pointer_comparisons = 0;
    uint64_t type_registration_allocations = 0;
    uint64_t type_registration_nanoseconds = 0;
    size_t type_registration_depth = 0;
    uint64_t semantic_type_calls = 0;
    uint64_t semantic_type_nanoseconds = 0;
    size_t semantic_type_depth = 0;
    IRBindingProfile symbol_bindings;
    IRBindingProfile local_bindings;
    std::array<IRNodeProfile, 256> expressions{};
    std::array<IRNodeProfile, 256> statements{};
    IRNodeProfileScope* current_node = nullptr;

};

static thread_local IRFunctionProfileState ir_function_profile_state;

class IRFunctionProfileSession final {
public:
    IRFunctionProfileSession() {
        IRFunctionProfileState& state = ir_function_profile_state;
        if (state.nested_program_depth++ == 0) {
            const char* path = vj_platform_getenv("VJ_IR_FUNCTION_PROFILE_FILE");
            state.enabled = path && path[0] != '\0';
            state.output_path = state.enabled ? path : "";
            state.type_output_path = state.enabled ? state.output_path + ".types.json" : "";
            state.records.clear();
            state.type_registration_calls = 0;
            state.type_pointer_comparisons = 0;
            state.type_registration_allocations = 0;
            state.type_registration_nanoseconds = 0;
            state.type_registration_depth = 0;
            state.semantic_type_calls = 0;
            state.semantic_type_nanoseconds = 0;
            state.semantic_type_depth = 0;
            state.symbol_bindings = {};
            state.local_bindings = {};
            if (state.enabled) {
                state.expressions = {};
                state.statements = {};
            }
            state.current_node = nullptr;

        }
    }

    ~IRFunctionProfileSession() {
        IRFunctionProfileState& state = ir_function_profile_state;
        if (--state.nested_program_depth != 0 || !state.enabled) return;
        FILE* output = fopen(state.output_path.c_str(), "a");
        if (output) {
            for (const IRFunctionProfileRecord& record : state.records) {
                fprintf(output, "%s\t%s\t%s\t%llu\n", record.module_path.c_str(),
                        record.function_name.c_str(), record.kind.c_str(),
                        static_cast<unsigned long long>(record.inclusive_microseconds));
            }
            fclose(output);
        }
        FILE* precise = fopen((state.output_path + ".nanoseconds.tsv").c_str(), "a");
        if (precise) {
            for (const IRFunctionProfileRecord& record : state.records) {
                fprintf(precise, "%s\t%s\t%s\t%llu\n", record.module_path.c_str(),
                        record.function_name.c_str(), record.kind.c_str(),
                        static_cast<unsigned long long>(record.inclusive_nanoseconds));
            }
            fclose(precise);
        }
        FILE* types = fopen(state.type_output_path.c_str(), "a");
        if (types) {
            fprintf(types, "{\"calls\":%llu,\"pointerComparisons\":%llu,"
                    "\"allocations\":%llu,\"inclusiveNanoseconds\":%llu}\n",
                    static_cast<unsigned long long>(state.type_registration_calls),
                    static_cast<unsigned long long>(state.type_pointer_comparisons),
                    static_cast<unsigned long long>(state.type_registration_allocations),
                    static_cast<unsigned long long>(state.type_registration_nanoseconds));
            fprintf(types, "{\"semanticTypeCalls\":%llu,\"semanticTypeOuterNanoseconds\":%llu}\n",
                    static_cast<unsigned long long>(state.semantic_type_calls),
                    static_cast<unsigned long long>(state.semantic_type_nanoseconds));
            fclose(types);
        }
        FILE* bindings = fopen((state.output_path + ".bindings.jsonl").c_str(), "a");
        if (bindings) {
            fprintf(bindings, "{\"symbolCalls\":%llu,\"symbolComparisons\":%llu,\"symbolNanoseconds\":%llu,"
                    "\"localCalls\":%llu,\"localComparisons\":%llu,\"localNanoseconds\":%llu}\n",
                    static_cast<unsigned long long>(state.symbol_bindings.calls),
                    static_cast<unsigned long long>(state.symbol_bindings.comparisons),
                    static_cast<unsigned long long>(state.symbol_bindings.nanoseconds),
                    static_cast<unsigned long long>(state.local_bindings.calls),
                    static_cast<unsigned long long>(state.local_bindings.comparisons),
                    static_cast<unsigned long long>(state.local_bindings.nanoseconds));
            fclose(bindings);
        }
        FILE* nodes = fopen((state.output_path + ".nodes.jsonl").c_str(), "a");
        if (nodes) {
            for (size_t index = 0; index < state.expressions.size(); ++index) {
                for (bool expression : {true, false}) {
                    const auto& entry = expression ? state.expressions[index] : state.statements[index];
                    if (!entry.calls) continue;
                    fprintf(nodes, "{\"family\":\"%s\",\"kind\":%zu,\"calls\":%llu,\"selfNanoseconds\":%llu}\n",
                            expression ? "expression" : "statement", index,
                            static_cast<unsigned long long>(entry.calls),
                            static_cast<unsigned long long>(entry.self_nanoseconds));
                }
            }
            fclose(nodes);
        }
        state.records.clear();
        state.enabled = false;
    }
};

// One shared stack excludes both expression and statement children from self time.
class IRNodeProfileScope final {
public:
    explicit IRNodeProfileScope(IRNodeProfile& profile)
        : profile_(profile), enabled_(ir_function_profile_state.enabled) {
        if (!enabled_) return;
        parent_ = ir_function_profile_state.current_node;
        ir_function_profile_state.current_node = this;
        ++profile_.calls;
        started_ = std::chrono::steady_clock::now();
    }
    ~IRNodeProfileScope() {
        if (!enabled_) return;
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - started_).count();
        const auto inclusive = static_cast<uint64_t>(std::max<int64_t>(0, elapsed));
        profile_.self_nanoseconds += inclusive > child_nanoseconds_ ? inclusive - child_nanoseconds_ : 0;
        ir_function_profile_state.current_node = parent_;
        if (parent_) parent_->child_nanoseconds_ += inclusive;
    }
    IRNodeProfileScope(const IRNodeProfileScope&) = delete;
    IRNodeProfileScope& operator=(const IRNodeProfileScope&) = delete;
private:
    IRNodeProfile& profile_;
    bool enabled_;
    IRNodeProfileScope* parent_ = nullptr;
    uint64_t child_nanoseconds_ = 0;
    std::chrono::steady_clock::time_point started_{};
};

class IRBindingProfileScope final {
public:
    explicit IRBindingProfileScope(IRBindingProfile& profile)
        : profile_(profile), enabled_(ir_function_profile_state.enabled) {
        if (enabled_) { ++profile_.calls; started_ = std::chrono::steady_clock::now(); }
    }
    void comparisons(size_t count) { if (enabled_) profile_.comparisons += count; }
    ~IRBindingProfileScope() {
        if (!enabled_) return;
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - started_).count();
        profile_.nanoseconds += static_cast<uint64_t>(std::max<int64_t>(0, elapsed));
    }
    IRBindingProfileScope(const IRBindingProfileScope&) = delete;
    IRBindingProfileScope& operator=(const IRBindingProfileScope&) = delete;
private:
    IRBindingProfile& profile_;
    bool enabled_;
    std::chrono::steady_clock::time_point started_{};
};

// Recursive recovery contributes once to the outer query interval.
class IRSemanticTypeProfileScope final {
public:
    IRSemanticTypeProfileScope() : enabled_(ir_function_profile_state.enabled) {
        if (!enabled_) return;
        auto& state = ir_function_profile_state;
        ++state.semantic_type_calls;
        outer_ = state.semantic_type_depth++ == 0;
        if (outer_) started_ = std::chrono::steady_clock::now();
    }
    ~IRSemanticTypeProfileScope() {
        if (!enabled_) return;
        auto& state = ir_function_profile_state;
        --state.semantic_type_depth;
        if (!outer_) return;
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - started_).count();
        state.semantic_type_nanoseconds += static_cast<uint64_t>(std::max<int64_t>(0, elapsed));
    }
    IRSemanticTypeProfileScope(const IRSemanticTypeProfileScope&) = delete;
    IRSemanticTypeProfileScope& operator=(const IRSemanticTypeProfileScope&) = delete;
private:
    bool enabled_;
    bool outer_ = false;
    std::chrono::steady_clock::time_point started_{};
};

class IRFunctionProfileScope final {
public:
    IRFunctionProfileScope(const char* module_path, const char* function_name)
        : enabled_(ir_function_profile_state.enabled),
          started_{} {
        if (enabled_) {
            module_path_ = module_path ? module_path : "";
            function_name_ = function_name ? function_name : "";
            kind_ = "incomplete";
            started_ = std::chrono::steady_clock::now();
        }
    }

    void setKind(const char* kind) {
        if (enabled_ && kind) kind_ = kind;
    }

    ~IRFunctionProfileScope() {
        if (!enabled_) return;
        const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - started_).count();
        const auto nanoseconds = static_cast<uint64_t>(std::max<int64_t>(0, elapsed));
        ir_function_profile_state.records.push_back({
            module_path_, function_name_, kind_,
            nanoseconds / 1000, nanoseconds});
    }

private:
    std::string module_path_;
    std::string function_name_;
    std::string kind_;
    bool enabled_;
    std::chrono::steady_clock::time_point started_;
};

static void ir_trace_imported_function(const char* event, const char* link_name) {
    if (!ir_module_support_trace_enabled()) {
        return;
    }

    const char* trace_path = vj_platform_getenv("VJ_IR_MODULE_TRACE_FILE");
    FILE* output = trace_path && trace_path[0] != '\0' ? fopen(trace_path, "a") : stderr;
    if (!output) {
        output = stderr;
    }
    fprintf(output, "[vj ir] imported-function.%s: %s\n", event,
            link_name ? link_name : "<unknown>");
    fflush(output);
    if (output != stderr) {
        fclose(output);
    }
}

static void ir_mark_module_support_compiled(IRBuilder* builder, const VJModule* mod) {
    if (!builder || !mod) return;
    const char* key = mod->resolved_path ? mod->resolved_path : mod->path;
    if (!key) return;
    builder->compiled_module_support_keys.emplace(key);
}

static bool ir_imported_function_compile_in_progress(const IRBuilder* builder,
                                                     const char* name) {
    if (!builder || !name) {
        return false;
    }
    return builder->compiling_imported_function_keys.find(name) !=
           builder->compiling_imported_function_keys.end();
}

static void ir_mark_imported_function_compile_in_progress(IRBuilder* builder, const char* name) {
    if (builder && name) {
        builder->compiling_imported_function_keys.emplace(name);
    }
}

static void ir_clear_imported_function_compile_in_progress(IRBuilder* builder, const char* name) {
    if (!builder || !name) {
        return;
    }
    builder->compiling_imported_function_keys.erase(name);
}

static IRFunction* ir_find_compiled_function(IRBuilder* builder, const char* name) {
    if (!name || !builder || !builder->module) return nullptr;
    auto const cached = builder->compiled_function_lookup_cache.find(name);
    if (cached != builder->compiled_function_lookup_cache.end()) {
        return cached->second;
    }
    for (IRFunction* existing = builder->module->first_function; existing; existing = existing->next) {
        if (existing->name && strcmp(existing->name, name) == 0) {
            builder->compiled_function_lookup_cache.emplace(name, existing);
            return existing;
        }
    }
    return nullptr;
}

static bool ir_function_already_compiled(IRBuilder* builder, const char* name) {
    return ir_find_compiled_function(builder, name) != nullptr;
}

static void ir_record_pending_global_init(IRBuilder* builder, IRValue* global,
                                          ASTExpr* initializer, SymbolTable* symbols) {
    if (!builder || !global || !initializer || !symbols) {
        return;
    }

    for (const auto& entry : builder->pending_global_inits) {
        if (entry.global == global) {
            return;
        }
    }

    builder->pending_global_inits.push_back(IRBuilder::PendingGlobalInit {
        global,
        initializer,
        symbols,
    });
}

static int compare_nullable_cstr(const char* lhs, const char* rhs) {
    if (lhs == rhs) return 0;
    if (!lhs) return -1;
    if (!rhs) return 1;
    return strcmp(lhs, rhs);
}

static bool ir_module_ready_for_lookup(const VJModule* module) {
    return module_is_ready_for_semantic_reuse(module);
}

struct ImportedModuleCollectionContext {
    IRBuilder* builder;
    std::vector<VJModule*>* collected;
    VJModuleLoader* module_loader;
    const char* from_module_path;
};


static VJModule* ir_resolve_module_symbol_module_with_loader(VJModuleLoader* module_loader,
                                                             const char* from_module_path,
                                                             const Symbol* module_sym) {
    return module_loader_resolve_symbol_owner(module_loader, module_sym, from_module_path,
                                              nullptr);
}

static VJModule* ir_resolve_module_symbol_module(IRBuilder* builder, const Symbol* module_sym) {
    VJModuleLoader* module_loader =
        (builder && builder->module_loader) ? (VJModuleLoader*)builder->module_loader : nullptr;
    const char* from_module_path = builder ? builder->current_source_module_path : nullptr;
    return ir_resolve_module_symbol_module_with_loader(module_loader, from_module_path, module_sym);
}

static bool ir_module_symbol_has_loader_error(IRBuilder* builder, const Symbol* module_sym) {
    if (!builder || !builder->module_loader || !module_sym || module_sym->kind != SYMBOL_MODULE) {
        return false;
    }
    const char* loader_error = nullptr;
    module_loader_resolve_symbol_owner((VJModuleLoader*)builder->module_loader, module_sym,
                                       builder->current_source_module_path, &loader_error);
    return (loader_error != nullptr) && loader_error[0] != '\0';
}

static void collect_imported_func_symbol(const Symbol* sym, std::vector<ImportedFuncEntry>& collected) {
    if (!sym) {
        return;
    }
    if (!(sym->flags & SYMBOL_FLAG_IMPORTED) || sym->kind != SYMBOL_FUNCTION) {
        return;
    }

    collected.push_back(ImportedFuncEntry { sym });
}

static void collect_imported_module_symbol(const Symbol* sym, ImportedModuleCollectionContext& ctx) {
    if (!sym) {
        return;
    }
    if (!ctx.collected) {
        return;
    }
    if (!(sym->flags & SYMBOL_FLAG_IMPORTED) || sym->kind != SYMBOL_MODULE) {
        return;
    }

    if (!ctx.module_loader) {
        ir_builder_set_error(ctx.builder, "Invalid checked import %s: compilation graph is absent",
                             sym->name);
        return;
    }
    VJModuleLoader* module_loader = ctx.module_loader;
    // NOLINTNEXTLINE(misc-const-correctness): collected dependency vectors own mutable module handles.
    if (ctx.builder->has_error) return;
    const char* error = nullptr;
    VJModule* module = module_loader_resolve_symbol_owner(
        module_loader, sym, ctx.from_module_path, &error);
    if (!ir_module_ready_for_lookup(module)) {
        ir_builder_set_error(ctx.builder, "Invalid checked import %s: %s", sym->name,
                             error ? error : "definition owner is not ready");
        return;
    }

    ctx.collected->push_back(module);
}

static void collect_imported_owner_symbol(const Symbol* sym, ImportedModuleCollectionContext& ctx) {
    if (!sym || !(sym->flags & SYMBOL_FLAG_IMPORTED) ||
        sym->kind == SYMBOL_MODULE) {
        return;
    }

    if (!ctx.collected) {
        return;
    }

    // NOLINTNEXTLINE(misc-const-correctness): collected dependency vectors own mutable module handles.
    if (ctx.builder->has_error) return;
    if (!sym->module_path || sym->module_path[0] == '\0') {
        ir_builder_set_error(ctx.builder, "Invalid checked import %s: definition identity is absent",
                             sym->name);
        return;
    }
    const char* error = nullptr;
    VJModule* module = module_loader_resolve_imported_symbol_owner(
        ctx.module_loader, sym, ctx.from_module_path, &error);
    if (!ir_module_ready_for_lookup(module)) {
        ir_builder_set_error(ctx.builder, "Invalid checked import %s: %s", sym->name,
                             error ? error : "definition owner is not ready");
        return;
    }
    ctx.collected->push_back(module);
}

static std::vector<ImportedFuncEntry> collect_imported_funcs_ordered(const SymbolTable* symbols) {
    std::vector<ImportedFuncEntry> collected;
    if (!symbols) {
        return collected;
    }

    vj::semantic::symbol_table_foreach(symbols, [&collected](const Symbol* symbol) {
        collect_imported_func_symbol(symbol, collected);
    });

    std::sort(collected.begin(), collected.end(),
              [](const ImportedFuncEntry& lhs, const ImportedFuncEntry& rhs) {
                  const Symbol* a = lhs.sym;
                  const Symbol* b = rhs.sym;

                  int const module_cmp = compare_nullable_cstr(a ? a->module_path : nullptr,
                                                               b ? b->module_path : nullptr);
                  if (module_cmp != 0) {
                      return module_cmp < 0;
                  }

                  if (a && b && a->location.line != b->location.line) {
                      return a->location.line < b->location.line;
                  }
                  if (a && b && a->location.column != b->location.column) {
                      return a->location.column < b->location.column;
                  }

                  int const name_cmp =
                      compare_nullable_cstr(a ? a->name : nullptr, b ? b->name : nullptr);
                  if (name_cmp != 0) {
                      return name_cmp < 0;
                  }

                  return (a ? a->index : 0) < (b ? b->index : 0);
              });

    collected.erase(std::unique(collected.begin(), collected.end(),
                                [](const ImportedFuncEntry& lhs, const ImportedFuncEntry& rhs) {
                                    return lhs.sym == rhs.sym;
                                }),
                    collected.end());

    return collected;
}

static std::vector<VJModule*> collect_imported_dependency_modules_ordered(
    IRBuilder* builder, const SymbolTable* symbols, VJModuleLoader* module_loader,
    const char* from_module_path) {
    std::vector<VJModule*> collected;
    if (!symbols) {
        return collected;
    }

    IRFunctionProfileScope dependency_profile(from_module_path, "<dependency-collection>");
    dependency_profile.setKind("dependency-collection");
    ImportedModuleCollectionContext ctx{builder, &collected, module_loader, from_module_path};

    vj::semantic::symbol_table_foreach(symbols, [&ctx](const Symbol* symbol) {
        collect_imported_module_symbol(symbol, ctx);
    });
    vj::semantic::symbol_table_foreach(symbols, [&ctx](const Symbol* symbol) {
        collect_imported_owner_symbol(symbol, ctx);
    });

    // The non-module imported-symbol pass includes functions and their defining
    // owners. A second function pass would rediscover the same dependency set.

    std::sort(collected.begin(), collected.end(), [](const VJModule* lhs, const VJModule* rhs) {
        int const path_cmp = compare_nullable_cstr(lhs ? lhs->resolved_path : nullptr,
                                                   rhs ? rhs->resolved_path : nullptr);
        if (path_cmp != 0) {
            return path_cmp < 0;
        }
        return lhs < rhs;
    });

    collected.erase(std::unique(collected.begin(), collected.end()), collected.end());
    return collected;
}

static void append_imported_module_support_items(IRBuilder* builder,
                                                 std::vector<VJModule*>* work_items,
                                                 std::vector<VJModule*>* scheduled_modules,
                                                 const SymbolTable* symbols,
                                                 VJModuleLoader* module_loader,
                                                 const char* from_module_path) {
    if (!builder || !work_items || !scheduled_modules || !symbols) {
        return;
    }

    std::vector<VJModule*> const collected =
        collect_imported_dependency_modules_ordered(builder, symbols, module_loader, from_module_path);

    if (builder->has_error) return;
    for (VJModule* module : collected) {
        if (!module || imported_module_already_scheduled(*scheduled_modules, module)) {
            continue;
        }
        scheduled_modules->push_back(module);
        work_items->push_back(module);
    }
}

static std::string ir_imported_function_schedule_key(IRBuilder* builder, const Symbol* sym,
                                                     VJModuleLoader* module_loader,
                                                     const char* from_module_path) {
    if (!builder || !sym) {
        return std::string();
    }

    const char* link_name = ir_builder_get_symbol_link_name(sym);
    if (!link_name || link_name[0] == '\0') {
        return std::string();
    }

    const char* module_path = sym->module_path;
    if (module_loader && sym->module_path && sym->module_path[0] != '\0') {
        VJModule const* owner = module_loader_load(static_cast<VJModuleLoader*>(module_loader),
                                                   sym->module_path, from_module_path);
        if (owner && owner->resolved_path && owner->resolved_path[0] != '\0') {
            module_path = owner->resolved_path;
        }
    }

    if (!module_path || module_path[0] == '\0') {
        return std::string(link_name);
    }

    char qualified_name[1024];
    const char* qualified = ir_builder_format_function_link_name(
        builder, module_path, link_name, qualified_name, sizeof(qualified_name));
    return qualified ? std::string(qualified) : std::string(link_name);
}

[[maybe_unused]] static void append_imported_function_work_items(std::vector<ImportedWorkItem>* work_items,
                                                std::vector<std::string>* scheduled_keys,
                                                IRBuilder* builder, VJModuleLoader* module_loader,
                                                const char* from_module_path,
                                                const SymbolTable* symbols) {
    if (!work_items || !scheduled_keys || !builder) {
        return;
    }

    std::vector<ImportedFuncEntry> const funcs = collect_imported_funcs_ordered(symbols);
    for (const ImportedFuncEntry& entry : funcs) {
        if (!entry.sym) {
            continue;
        }
        std::string key = ir_imported_function_schedule_key(
            builder, entry.sym, module_loader, from_module_path);
        if (key.empty() || imported_function_already_scheduled(*scheduled_keys, key)) {
            continue;
        }
        scheduled_keys->push_back(std::move(key));
        work_items->push_back(ImportedWorkItem {
            entry.sym,
        });
    }
}


static bool ir_program_decl_needs_runtime_init(ASTDecl* decl) {
    if (!decl) {
        return false;
    }

    ASTDecl const* target = decl;
    if (target->type == DECL_EXPORT && target->as.export_decl &&
        target->as.export_decl->kind == EXPORT_DECLARATION &&
        target->as.export_decl->as.decl.declaration) {
        target = target->as.export_decl->as.decl.declaration;
    }

    return target->type == DECL_VARIABLE && target->as.var.initializer != nullptr;
}

static ASTDecl* ir_decl_unwrap_export_declaration(ASTDecl* decl) {
    if (!decl) {
        return nullptr;
    }

    if (decl->type == DECL_EXPORT && decl->as.export_decl &&
        decl->as.export_decl->kind == EXPORT_DECLARATION &&
        decl->as.export_decl->as.decl.declaration) {
        return decl->as.export_decl->as.decl.declaration;
    }

    return decl;
}

static bool ast_decl_is_named_main(ASTDecl* decl) {
    if (!decl) {
        return false;
    }

    ASTDecl const* target = decl;
    if (target->type == DECL_EXPORT && target->as.export_decl &&
        target->as.export_decl->kind == EXPORT_DECLARATION &&
        target->as.export_decl->as.decl.declaration) {
        target = target->as.export_decl->as.decl.declaration;
    }

    if (target->type != DECL_FUNCTION) {
        return false;
    }

    ASTFuncDecl const* func = &target->as.func;
    return func->name_length == 4 && memcmp(func->name, "main", 4) == 0;
}

static bool ast_program_has_function_named(const ASTProgram* program, const char* name) {
    if (!program || !name) return false;
    const size_t name_length = strlen(name);
    for (size_t i = 0; i < program->decl_count; ++i) {
        ASTDecl const* target = ir_decl_unwrap_export_declaration(program->declarations[i]);
        if (!target || target->type != DECL_FUNCTION || !target->as.func.name) continue;
        if (target->as.func.name_length == name_length &&
            memcmp(target->as.func.name, name, name_length) == 0) {
            return true;
        }
    }
    return false;
}

static bool ir_module_decl_is_exported_entry(const VJModule* module, const ASTDecl* decl) {
    if (!module || !decl) {
        return false;
    }

    if (decl->type == DECL_EXPORT && decl->as.export_decl &&
        decl->as.export_decl->kind == EXPORT_DECLARATION &&
        decl->as.export_decl->as.decl.declaration) {
        return true;
    }
    const ASTDecl* exported_decl = decl;

    for (size_t i = 0; i < module->export_count; i++) {
        const VJExportDecl* exp = &module->exports[i];
        if (exp->kind == EXPORT_DECLARATION && exp->as.decl.declaration == exported_decl) {
            return true;
        }
    }

    return false;
}

static bool ir_module_decl_is_local_helper(const VJModule* module, const ASTDecl* decl) {
    if (!decl || decl->type != DECL_FUNCTION) {
        return false;
    }

    if (ast_decl_is_named_main(const_cast<ASTDecl*>(decl))) {
        return false;
    }

    return !ir_module_decl_is_exported_entry(module, decl);
}

static bool ir_module_decl_should_precompile_local_helper(const VJModule* module,
                                                          SymbolTable* module_symbols,
                                                          const ASTDecl* decl) {
    if (!ir_module_decl_is_local_helper(module, decl)) {
        return false;
    }

    if (ir_func_decl_has_explicit_signature(&decl->as.func)) {
        return true;
    }

    Symbol const* func_sym =
        ir_builder_lookup_function_symbol_for_decl(module_symbols, const_cast<ASTDecl*>(decl));
    return (func_sym != nullptr) && ir_semantic_function_type_is_concrete(func_sym->type);
}

static void ir_compile_module_support(IRBuilder* builder, VJModule* orig_module);
static VJModule* ir_require_body_complete_module(IRBuilder* builder,
                                                  VJModule* module);
static bool ir_emit_struct_methods(IRBuilder* builder, ASTStructDecl* struct_decl,
                                   SymbolTable* symbols);
static bool ir_emit_impl_methods(IRBuilder* builder, ASTImplDecl* impl_decl,
                                 SymbolTable* symbols);

static void ir_compile_module_globals(IRBuilder* builder, VJModule* orig_module,
                                      SymbolTable* module_symbols, ASTProgram* module_prog) {
    if (!builder || !orig_module || !module_symbols || !module_prog) {
        return;
    }
    ir_builder_set_module_phase(builder, orig_module, IR_MODULE_PHASE_GLOBALS);

    for (size_t i = 0; i < module_prog->decl_count; i++) {
        ASTDecl const* decl = ir_decl_unwrap_export_declaration(module_prog->declarations[i]);
        if (!decl || decl->type != DECL_VARIABLE) {
            continue;
        }

        ASTVarDecl const* var = &decl->as.var;

        char name_buf[256];
        size_t const len =
            var->name_length < sizeof(name_buf) - 1 ? var->name_length : sizeof(name_buf) - 1;
        memcpy(name_buf, var->name, len);
        name_buf[len] = '\0';

        const Symbol* var_sym = symbol_table_lookup(module_symbols, name_buf);
        if (!var_sym || !var_sym->type) {
            continue;
        }
        if (ir_builder_get_symbol_value(builder, var_sym)) {
            continue;
        }

        IRType* var_type = ir_builder_ast_type_to_ir(builder, var_sym->type);
        if (!var_type) {
            var_type = ir_type_create_primitive(IR_TYPE_I64);
        }

        IRValue* global = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!global || !builder->module) {
            vj_heap_free(global);
            continue;
        }
        global->kind = IR_VALUE_GLOBAL;
        global->type = ir_type_create_pointer(var_type);
        char global_name_buf[1024];
        const char* global_name = ir_builder_format_global_link_name(
            builder, orig_module->resolved_path, name_buf, global_name_buf, sizeof(global_name_buf));
        global->name = vj_heap_strdup(global_name ? global_name : name_buf);
        global->id = builder->module->next_value_id++;

        for (size_t g = 0; g < builder->module->global_count; g++) {
            IRValue* existing = builder->module->globals[g];
            if (!existing || !existing->name || !global->name ||
                strcmp(existing->name, global->name) != 0) {
                continue;
            }
            ir_builder_set_symbol_value(builder, var_sym, existing);
            vj_heap_free(global->name);
            vj_heap_free(global);
            global = nullptr;
            break;
        }
        if (!global) {
            continue;
        }

        builder->module->globals = static_cast<IRValue**>(
            vj_heap_realloc(builder->module->globals,
                    (builder->module->global_count + 1) * sizeof(IRValue*)));
        if (!builder->module->globals) {
            vj_heap_free(global->name);
            vj_heap_free(global);
            continue;
        }
        builder->module->globals[builder->module->global_count++] = global;
        ir_builder_set_symbol_value(builder, var_sym, global);
    }
}

static void ir_enqueue_module_global_initializers(IRBuilder* builder, SymbolTable* module_symbols,
                                                  ASTProgram* module_prog) {
    if (!builder || !module_symbols || !module_prog) {
        return;
    }

    for (size_t i = 0; i < module_prog->decl_count; i++) {
        ASTDecl const* decl = ir_decl_unwrap_export_declaration(module_prog->declarations[i]);
        if (!decl || decl->type != DECL_VARIABLE) {
            continue;
        }

        ASTVarDecl const* var = &decl->as.var;
        if (!var->initializer) {
            continue;
        }

        char name_buf[256];
        size_t const len =
            var->name_length < sizeof(name_buf) - 1 ? var->name_length : sizeof(name_buf) - 1;
        memcpy(name_buf, var->name, len);
        name_buf[len] = '\0';

        const Symbol* var_sym = symbol_table_lookup(module_symbols, name_buf);
        if (!var_sym) {
            continue;
        }

        IRValue* global = ir_builder_get_symbol_value(builder, var_sym);
        if (!global || global->kind != IR_VALUE_GLOBAL) {
            continue;
        }

        ir_record_pending_global_init(builder, global, var->initializer, module_symbols);
    }
}

static void ir_compile_module_local_helpers(IRBuilder* builder, VJModule* orig_module,
                                            SymbolTable* module_symbols, ASTProgram* module_prog) {
    if (!builder || !orig_module || !module_symbols || !module_prog) {
        return;
    }
    assert(ir_builder_get_module_phase(builder, orig_module) >= IR_MODULE_PHASE_GLOBALS &&
           "local helper IR emitted before module globals");
    ir_builder_set_module_phase(builder, orig_module, IR_MODULE_PHASE_LOCAL_HELPERS);

    // Explicit-signature helpers are safe to precompile deterministically here,
    // which reduces callback-order dependence for imported entry points. Helpers
    // that still rely on inferred signatures stay on the on-demand path so we do
    // not lock incomplete return types before their real call context exists.

    const char* saved_source_module_path = builder->current_source_module_path;
    if (orig_module->resolved_path) {
        builder->current_source_module_path = orig_module->resolved_path;
    }

    bool made_progress = true;
    while (made_progress) {
        made_progress = false;

        for (size_t i = 0; i < module_prog->decl_count; i++) {
            ASTDecl* decl = module_prog->declarations[i];
            if (!decl) {
                continue;
            }

            ASTDecl* target = decl;
            if (target->type == DECL_EXPORT && target->as.export_decl &&
                target->as.export_decl->kind == EXPORT_DECLARATION &&
                target->as.export_decl->as.decl.declaration) {
                target = target->as.export_decl->as.decl.declaration;
            }

            if (!target || target->type != DECL_FUNCTION ||
                !ir_module_decl_should_precompile_local_helper(orig_module, module_symbols,
                                                               target)) {
                continue;
            }

            char qualified_name_buf[1024];
            const char* compiled_name = ir_builder_format_decl_link_name(
                builder, module_symbols, target, qualified_name_buf,
                sizeof(qualified_name_buf));
            if (ir_function_already_compiled(builder, compiled_name)) {
                continue;
            }

            IRFunction const* built = ir_builder_build_function(builder, target, module_symbols);
            if (built) {
                made_progress = true;
            } else if (builder->has_error) {
                builder->has_error = false;
                vj_heap_free(builder->error_message);
                builder->error_message = nullptr;
            }
        }
    }

    builder->current_source_module_path = saved_source_module_path;
}

static void ir_compile_module_dependency_support(IRBuilder* builder, VJModule* orig_module,
                                                 SymbolTable* module_symbols) {
    if (!builder || !orig_module || !module_symbols || !builder->module_loader) {
        return;
    }

    std::vector<VJModule*> dependency_modules;
    std::vector<VJModule*> scheduled_modules;
    append_imported_module_support_items(builder, &dependency_modules, &scheduled_modules, module_symbols,
                                         builder->module_loader, orig_module->resolved_path);

    for (VJModule* dependency_module : dependency_modules) {
        if (!dependency_module || dependency_module == orig_module) {
            continue;
        }
        ir_compile_module_support(builder, dependency_module);
    }
}

static void ir_compile_module_type_methods(IRBuilder* builder, VJModule* orig_module,
                                           SymbolTable* module_symbols,
                                           ASTProgram* module_prog) {
    if (!builder || !orig_module || !module_symbols || !module_prog) {
        return;
    }

    const char* saved_source_module_path = builder->current_source_module_path;
    if (orig_module->resolved_path) {
        builder->current_source_module_path = orig_module->resolved_path;
    }

    for (size_t i = 0; i < module_prog->decl_count; i++) {
        ASTDecl* target = ir_decl_unwrap_export_declaration(module_prog->declarations[i]);
        if (!target) {
            continue;
        }

        if (target->type == DECL_STRUCT) {
            (void)ir_emit_struct_methods(builder, &target->as.struct_decl, module_symbols);
        } else if (target->type == DECL_IMPL) {
            (void)ir_emit_impl_methods(builder, &target->as.impl, module_symbols);
        }
    }

    builder->current_source_module_path = saved_source_module_path;
}

static void ir_compile_module_exported_functions(IRBuilder* builder, VJModule* orig_module,
                                                 SymbolTable* module_symbols,
                                                 ASTProgram* module_prog) {
    if (!builder || !orig_module || !module_symbols || !module_prog) {
        return;
    }
    assert(ir_builder_get_module_phase(builder, orig_module) >= IR_MODULE_PHASE_LOCAL_HELPERS &&
           "exported function IR emitted before local helper IR");
    ir_builder_set_module_phase(builder, orig_module, IR_MODULE_PHASE_EXPORTED_FUNCTIONS);

    const char* saved_source_module_path = builder->current_source_module_path;
    if (orig_module->resolved_path) {
        builder->current_source_module_path = orig_module->resolved_path;
    }

    bool made_progress = true;
    while (made_progress) {
        made_progress = false;

        for (size_t i = 0; i < module_prog->decl_count; i++) {
            ASTDecl* decl = module_prog->declarations[i];
            if (!decl) {
                continue;
            }

            ASTDecl* target = decl;
            if (target->type == DECL_EXPORT && target->as.export_decl &&
                target->as.export_decl->kind == EXPORT_DECLARATION &&
                target->as.export_decl->as.decl.declaration) {
                target = target->as.export_decl->as.decl.declaration;
            }

            if (!target || target->type != DECL_FUNCTION || ast_decl_is_named_main(target) ||
                !ir_module_decl_is_exported_entry(orig_module, decl)) {
                continue;
            }

            char qualified_name_buf[1024];
            const char* compiled_name = ir_builder_format_decl_link_name(
                builder, module_symbols, target, qualified_name_buf,
                sizeof(qualified_name_buf));
            if (ir_function_already_compiled(builder, compiled_name)) {
                continue;
            }

            IRFunction const* built = ir_builder_build_function(builder, target, module_symbols);
            if (built) {
                made_progress = true;
            } else if (builder->has_error) {
                builder->has_error = false;
                vj_heap_free(builder->error_message);
                builder->error_message = nullptr;
            }
        }

    }

    builder->current_source_module_path = saved_source_module_path;
}

static bool ir_builder_paths_equal(const char* lhs, const char* rhs) {
    if (!lhs || !rhs) {
        return false;
    }
    char lhs_real[1024];
    char rhs_real[1024];
    const char* lhs_cmp = lhs;
    const char* rhs_cmp = rhs;
#ifdef _WIN32
    if (_fullpath(lhs_real, lhs, sizeof(lhs_real))) {
#else
    if (realpath(lhs, lhs_real)) { // NOLINT(misc-include-cleaner): POSIX realpath is declared by the platform stdlib header.
#endif
        lhs_cmp = lhs_real;
    }
#ifdef _WIN32
    if (_fullpath(rhs_real, rhs, sizeof(rhs_real))) {
#else
    if (realpath(rhs, rhs_real)) {
#endif
        rhs_cmp = rhs_real;
    }
    return strcmp(lhs_cmp, rhs_cmp) == 0;
}

static bool ir_import_path_is_prebuilt_bundle(const char* import_path);

static bool ir_import_path_is_prebuilt_bundle(const char* import_path) {
    if (!import_path || import_path[0] == '\0') {
        return false;
    }

    // Product stdlib, including stdlib/express/, is path-derived (matches
    // ir_module_path_is_prebuilt_stdlib / build_filter_app_module_paths).
    // Do not classify an arbitrary application directory named "express" as
    // prebuilt: doing so emits external declarations without compiling the
    // application's corresponding link unit.
    // Exclude test-only helpers that are never shipped in NLE.
    if (ir_module_path_is_prebuilt_stdlib(import_path) || module_is_stdlib(import_path) ||
        strstr(import_path, "/std/") != nullptr || strstr(import_path, "\\std\\") != nullptr ||
        strncmp(import_path, "std.", 4) == 0 || strncmp(import_path, "std:", 4) == 0 ||
        strncmp(import_path, "std/", 4) == 0 || strncmp(import_path, "std\\", 4) == 0) {
        return strstr(import_path, "fnTestLib") == nullptr;
    }
    return false;
}

static bool ir_module_is_external_link_unit(IRBuilder* builder, const VJModule* mod) {
    if (!builder || !mod || !mod->resolved_path) {
        return false;
    }
    if (module_is_authenticated_executable_owner(mod)) {
        // Both installed aggregate modules and application-pack modules are
        // declaration-only at this source boundary. Their executable bodies
        // are supplied by their authenticated executable owner: the aggregate
        // for installed dependencies, or the per-module artifact for app code.
        // A transient lazy source provider has no executable owner yet. It
        // must hydrate the implementation from source so deferred bodies see
        // the real dependent type tables. Only the installed-aggregate source
        // lane may treat these interfaces as external here.
        return builder->use_installed_bytecode_aggregate;
    }
    if (builder->use_prebuilt_stdlib_link &&
        ir_import_path_is_prebuilt_bundle(mod->resolved_path)) {
        return true;
    }
    if (builder->split_app_module_path &&
        !ir_builder_paths_equal(builder->split_app_module_path, mod->resolved_path)) {
        return true;
    }
    return false;
}

static bool ir_imported_symbol_is_external_link_unit(IRBuilder* builder, const Symbol* sym,
                                                     VJModule* mod) {
    if (!builder) {
        return false;
    }
    if (mod && ir_module_is_external_link_unit(builder, mod)) {
        return true;
    }
    const char* import_path = (mod && mod->resolved_path) ? mod->resolved_path : nullptr;
    if (!import_path && sym) {
        import_path = sym->module_path;
    }
    if (!import_path) {
        return false;
    }
    if (builder->use_prebuilt_stdlib_link && ir_import_path_is_prebuilt_bundle(import_path)) {
        return true;
    }
    if (builder->split_app_module_path && !ir_import_path_is_prebuilt_bundle(import_path) &&
        !ir_builder_paths_equal(builder->split_app_module_path, import_path)) {
        return true;
    }
    return false;
}

static VJModule* ir_emit_external_imported_function(const Symbol* sym, ImportedFuncContext* ctx,
                                                    VJModule* orig_module,
                                                    SymbolTable* symbols_to_use,
                                                    ASTDecl* func_decl) {
    if (!ctx || !ctx->builder || !func_decl) {
        return nullptr;
    }

    VJModule* owner = orig_module;
    if (!owner && ctx->module_loader && sym && sym->module_path) {
        owner = module_loader_load((VJModuleLoader*)ctx->module_loader, sym->module_path,
                                   ctx->builder->current_source_module_path);
    }

    const char* saved_source_module_path = ctx->builder->current_source_module_path;
    if (owner && owner->resolved_path) {
        ctx->builder->current_source_module_path = owner->resolved_path;
    } else if (sym && sym->module_path) {
        ctx->builder->current_source_module_path = sym->module_path;
    }

    ctx->builder->emit_external_only = true;
    IRFunction const* external_func =
        ir_builder_build_function(ctx->builder, func_decl, symbols_to_use);
    ctx->builder->emit_external_only = false;
    ctx->builder->current_source_module_path = saved_source_module_path;
    return external_func ? owner : nullptr;
}

static void ir_emit_external_module_externs(IRBuilder* builder, VJModule* orig_module) {
    ASTProgram* module_prog = module_get_ast_for_reuse(orig_module);
    SymbolTable* module_symbols =
        ir_module_semantic_symbols_for_lookup(builder, orig_module);
    if (!builder || !orig_module || !module_prog || !module_symbols) {
        return;
    }

    const char* saved_source_module_path = builder->current_source_module_path;
    if (orig_module->resolved_path) {
        builder->current_source_module_path = orig_module->resolved_path;
    }
    bool const saved_external_only = builder->emit_external_only;
    builder->emit_external_only = true;
    ir_builder_set_module_phase(builder, orig_module, IR_MODULE_PHASE_LOCAL_HELPERS);

    bool const emit_all_sibling_stubs =
        (builder->split_app_module_path != nullptr) && (orig_module->resolved_path != nullptr) &&
        !ir_import_path_is_prebuilt_bundle(orig_module->resolved_path);
    if (emit_all_sibling_stubs) {
        for (size_t i = 0; i < module_prog->decl_count; i++) {
            ASTDecl* target = ir_decl_unwrap_export_declaration(module_prog->declarations[i]);
            if (!target || target->type != DECL_FUNCTION || ast_decl_is_named_main(target)) {
                continue;
            }

            char qualified_name_buf[1024];
            const char* compiled_name = ir_builder_format_decl_link_name(
                builder, module_symbols, target, qualified_name_buf,
                sizeof(qualified_name_buf));
            if (ir_function_already_compiled(builder, compiled_name)) {
                continue;
            }

            (void)ir_builder_build_function(builder, target, module_symbols);
        }

        for (size_t i = 0; i < module_prog->decl_count; i++) {
            ASTDecl* target = ir_decl_unwrap_export_declaration(module_prog->declarations[i]);
            if (!target) {
                continue;
            }
            if (target->type == DECL_STRUCT) {
                (void)ir_emit_struct_methods(builder, &target->as.struct_decl, module_symbols);
            } else if (target->type == DECL_IMPL) {
                (void)ir_emit_impl_methods(builder, &target->as.impl, module_symbols);
            }
        }
    } else {
        ir_compile_module_exported_functions(builder, orig_module, module_symbols, module_prog);
    }

    builder->emit_external_only = saved_external_only;
    builder->current_source_module_path = saved_source_module_path;
}

static void ir_compile_module_support(IRBuilder* builder, VJModule* orig_module) {
    if (!builder || !orig_module) {
        return;
    }

    // A semantic-interface pack is deliberately declaration-only. It is
    // valid for import binding, but it cannot be used as an implementation
    // AST for generic source-to-IR compilation. Hydrate the canonical module
    // from source before entering the implementation phases. Split/prebuilt
    // lanes are handled as external link units below and therefore retain the
    // authenticated aggregate boundary instead of reloading the source.
    if (orig_module->semantic_interface_only && !builder->split_app_module_path &&
        !ir_module_is_external_link_unit(builder, orig_module)) {
        orig_module = ir_require_body_complete_module(builder, orig_module);
        if (!orig_module) {
            return;
        }
    }

    ASTProgram* module_prog = ir_module_ast_for_metadata(orig_module);
    SymbolTable* module_symbols =
        ir_module_semantic_symbols_for_lookup(builder, orig_module);
    if (!module_prog || !module_symbols) {
        return;
    }
    if (orig_module->resolved_path && orig_module->resolved_path[0] != '\0') {
        builder->hydrated_module_symbols[orig_module->resolved_path] = module_symbols;
    }
    if (ir_module_support_already_compiled(builder, orig_module)) {
        ir_trace_module_support("reuse", orig_module);
        return;
    }
    // Reflection ownership is published as part of module support. Keep the
    // already-published identity fast path before these AST walks: imported
    // call lowering can revisit the same module many times.
    ir_track_module_reflection_types(builder, module_prog, module_symbols);
    ir_track_module_reflection_exports(builder, orig_module, module_symbols, module_prog);
    ir_trace_module_support("begin", orig_module);
    if (ir_module_is_external_link_unit(builder, orig_module)) {
        ir_mark_module_support_compiled(builder, orig_module);
        if (builder->use_installed_bytecode_aggregate &&
            orig_module->semantic_interface_only) {
            // The authenticated installed aggregate owns every executable
            // body in this interface module. Do not enumerate and materialize
            // an external stub for every export during source startup; the
            // imported-symbol path creates the one required declaration when
            // a call is actually lowered. This is the metadata-only side of
            // the V8 lazy compilation boundary.
            ir_trace_module_support("external-deferred", orig_module);
            return;
        }
        ir_emit_external_module_externs(builder, orig_module);
        ir_trace_module_support("external-complete", orig_module);
        return;
    }
    ir_mark_module_support_compiled(builder, orig_module);

    ir_compile_module_globals(builder, orig_module, module_symbols, module_prog);
    ir_trace_module_support("globals-complete", orig_module);
    ir_compile_module_dependency_support(builder, orig_module, module_symbols);
    ir_trace_module_support("dependencies-complete", orig_module);
    ir_enqueue_module_global_initializers(builder, module_symbols, module_prog);
    ir_compile_module_local_helpers(builder, orig_module, module_symbols, module_prog);
    ir_trace_module_support("helpers-complete", orig_module);
    ir_compile_module_type_methods(builder, orig_module, module_symbols, module_prog);
    ir_compile_module_exported_functions(builder, orig_module, module_symbols, module_prog);
    ir_trace_module_support("complete", orig_module);
}

static VJModule* ir_require_body_complete_module(IRBuilder* builder,
                                                  VJModule* module) {
    if (!builder || !module || !module->semantic_interface_only ||
        builder->split_app_module_path || ir_module_is_external_link_unit(builder, module)) {
        return module;
    }
    ir_builder_set_error(
        builder,
        "Executable lowering requires a body-complete package owner; source hydration is retired: %s",
        module->resolved_path ? module->resolved_path : "<unknown>");
    return nullptr;
}

static VJModule* ir_resolve_imported_function_module(const Symbol* sym, ImportedFuncContext* ctx,
                                                     SymbolTable** symbols_to_use) {
    IRFunctionProfileScope owner_profile(nullptr, sym ? sym->name : nullptr);
    owner_profile.setKind("call-definition-owner");
    if (symbols_to_use) {
        *symbols_to_use = ctx ? ctx->symbols : nullptr;
    }
    if (!ctx || !sym || !ctx->module_loader || !sym->module_path) {
        return nullptr;
    }

    // Imported symbols carry their defining owner from semantic binding. A
    // source body may replace an interface view, but never its module identity.
    const char* owner_identity = sym->definition_owner
        ? sym->definition_owner->resolved_path : sym->module_path;
    VJModule* orig_module = module_loader_get_definition_owner(
        static_cast<VJModuleLoader*>(ctx->module_loader), owner_identity);
    if (!orig_module) {
        ir_builder_set_error(ctx->builder,
            "Imported definition owner is absent from the checked module graph: %s",
            owner_identity ? owner_identity : "<missing>");
        return nullptr;
    }
    if (SymbolTable* module_symbols =
            ir_module_semantic_symbols_for_lookup(ctx->builder, orig_module)) {
        if (symbols_to_use) {
            *symbols_to_use = module_symbols;
        }
    }
    return orig_module;
}

static bool ir_decl_matches_function_symbol(ASTDecl* decl, const Symbol* sym) {
    if (!decl || !sym || decl->type != DECL_FUNCTION || sym->kind != SYMBOL_FUNCTION) {
        return false;
    }

    const char* sym_name =
        (sym->link_name && sym->link_name[0] != '\0') ? sym->link_name : sym->name;
    size_t sym_name_len = 0;
    if (sym->link_name && sym->link_name[0] != '\0') {
        sym_name_len = strlen(sym->link_name);
    } else if (sym->name) {
        sym_name_len = strlen(sym->name);
    }
    if (!sym_name || sym_name_len == 0) {
        return false;
    }

    ASTFuncDecl const* func = &decl->as.func;
    return func->name_length == sym_name_len && memcmp(func->name, sym_name, sym_name_len) == 0;
}

static ASTDecl* ir_find_module_function_decl(VJModule* module, const Symbol* sym) {
    if (!module || !module->ast || !sym || sym->kind != SYMBOL_FUNCTION) {
        return nullptr;
    }

    for (size_t i = 0; i < module->ast->decl_count; i++) {
        // NOLINTNEXTLINE(misc-const-correctness): declaration metadata is stored in Symbol::data.
        ASTDecl* decl = module->ast->declarations[i];
        if (!decl) {
            continue;
        }

        ASTDecl* target = decl;
        if (target->type == DECL_EXPORT && target->as.export_decl &&
            target->as.export_decl->kind == EXPORT_DECLARATION &&
            target->as.export_decl->as.decl.declaration) {
            target = target->as.export_decl->as.decl.declaration;
        }

        if (ir_decl_matches_function_symbol(target, sym) && target->as.func.body) {
            return target;
        }
    }

    return nullptr;
}

static ASTDecl* ir_find_module_qualified_method_decl(VJModule* module, const Symbol* sym) {
    if (!module || !module->ast || !sym || sym->kind != SYMBOL_FUNCTION || !sym->name) {
        return nullptr;
    }

    const char* separator = strstr(sym->name, "::");
    if (!separator) {
        return nullptr;
    }

    size_t const owner_len = (size_t)(separator - sym->name);
    const char* method_name = separator + 2;
    size_t const method_len = strlen(method_name);
    if (owner_len == 0 || method_len == 0) {
        return nullptr;
    }

    for (size_t i = 0; i < module->ast->decl_count; i++) {
        // NOLINTNEXTLINE(misc-const-correctness): declaration metadata is stored in Symbol::data.
        ASTDecl* decl = module->ast->declarations[i];
        if (!decl) {
            continue;
        }

        ASTDecl const* target = decl;
        if (target->type == DECL_EXPORT && target->as.export_decl &&
            target->as.export_decl->kind == EXPORT_DECLARATION &&
            target->as.export_decl->as.decl.declaration) {
            target = target->as.export_decl->as.decl.declaration;
        }

        if (target->type == DECL_STRUCT) {
            ASTStructDecl const* struct_decl = &target->as.struct_decl;
            if (!struct_decl->name || struct_decl->name_length != owner_len ||
                strncmp(struct_decl->name, sym->name, owner_len) != 0) {
                continue;
            }
            for (size_t m = 0; m < struct_decl->method_count; m++) {
                ASTDecl* method_decl = struct_decl->methods[m];
                if (!method_decl || method_decl->type != DECL_FUNCTION) {
                    continue;
                }
                ASTFuncDecl const* func_decl = &method_decl->as.func;
                if (func_decl->name && func_decl->name_length == method_len &&
                    strncmp(func_decl->name, method_name, method_len) == 0) {
                    return method_decl;
                }
            }
            continue;
        }

        if (target->type == DECL_IMPL) {
            ASTImplDecl const* impl_decl = &target->as.impl;
            if (!impl_decl->type_name || impl_decl->type_name_length != owner_len ||
                strncmp(impl_decl->type_name, sym->name, owner_len) != 0) {
                continue;
            }
            for (size_t m = 0; m < impl_decl->method_count; m++) {
                ASTDecl* method_decl = impl_decl->methods[m];
                if (!method_decl || method_decl->type != DECL_FUNCTION) {
                    continue;
                }
                ASTFuncDecl const* func_decl = &method_decl->as.func;
                if (func_decl->name && func_decl->name_length == method_len &&
                    strncmp(func_decl->name, method_name, method_len) == 0) {
                    return method_decl;
                }
            }
        }
    }

    return nullptr;
}

static ASTDecl* ir_resolve_imported_function_decl(const Symbol* sym, VJModule* orig_module) {
    if (!sym || sym->kind != SYMBOL_FUNCTION) {
        return nullptr;
    }

    ASTDecl* module_decl = ir_find_module_function_decl(orig_module, sym);
    if (module_decl) {
        return module_decl;
    }

    module_decl = ir_find_module_qualified_method_decl(orig_module, sym);
    if (module_decl) {
        return module_decl;
    }

    ASTDecl* raw_decl = ir_builder_get_symbol_decl(sym);
    if (!raw_decl) {
        return nullptr;
    }
    return raw_decl->type == DECL_FUNCTION ? raw_decl : nullptr;
}

static bool ir_builder_decl_ptr_valid(const ASTDecl* decl) {
    return decl != nullptr;
}

static bool ir_builder_decl_type_valid(ASTDeclType type) {
    return type >= DECL_VARIABLE && type <= DECL_TYPE_ALIAS;
}

static ASTDecl* ir_builder_get_symbol_decl(const Symbol* sym) {
    if (!sym) {
        return nullptr;
    }

    ASTDecl* raw_decl = sym->declaration;
    if (!ir_builder_decl_ptr_valid(raw_decl) || !ir_builder_decl_type_valid(raw_decl->type)) {
        return nullptr;
    }

    if (raw_decl->type == DECL_EXPORT && raw_decl->as.export_decl &&
        raw_decl->as.export_decl->kind == EXPORT_DECLARATION &&
        raw_decl->as.export_decl->as.decl.declaration) {
        raw_decl = raw_decl->as.export_decl->as.decl.declaration;
        if (!raw_decl || !ir_builder_decl_type_valid(raw_decl->type)) {
            return nullptr;
        }
    }

    return raw_decl;
}


static const char* ir_builder_get_symbol_link_name(const Symbol* sym) {
    if (!sym) {
        return nullptr;
    }

    if (sym->link_name && sym->link_name[0] != '\0') {
        return sym->link_name;
    }

    return sym->name;
}

static const char* ir_builder_canonical_module_key(const char* module_key) {
    if (!module_key || module_key[0] == '\0') {
        return module_key;
    }
    const char* slash_stdlib = strstr(module_key, "/stdlib/");
    if (slash_stdlib) {
        return slash_stdlib + 1;
    }
    const char* back_stdlib = strstr(module_key, "\\stdlib\\");
    if (back_stdlib) {
        return back_stdlib + 1;
    }
    if (strncmp(module_key, "stdlib/", 7) == 0 || strncmp(module_key, "stdlib\\", 7) == 0) {
        return module_key;
    }
    return module_key;
}

static const char* ir_builder_format_function_link_name(IRBuilder* builder, const char* module_key,
                                                        const char* base_name, char* scratch,
                                                        size_t scratch_size) {
    if (!base_name || base_name[0] == '\0') {
        return nullptr;
    }
    /* C runtime entry must stay unqualified on every platform and build mode. */
    if (strcmp(base_name, "main") == 0 || strcmp(base_name, "__original_main") == 0) {
        return base_name;
    }

    // The prepared-image handoff is an application entry contract, not a
    // normal cross-module export.  Keep the entry module's deserialize hook
    // addressable by the runtime's stable name after split-module linking;
    // qualifying it would leave the hook present in the artifact but hidden
    // from the process-local restore path.
    if (builder && builder->split_app_is_entry &&
        (strcmp(base_name, "__vj_prepare") == 0 ||
         strcmp(base_name, "__vj_deserialize_main") == 0)) {
        return base_name;
    }

    module_key = ir_builder_canonical_module_key(module_key);
    if ((!module_key || module_key[0] == '\0') && builder && builder->split_app_module_path) {
        module_key = ir_builder_canonical_module_key(builder->split_app_module_path);
        if ((!module_key || module_key[0] == '\0') && builder->current_source_module_path) {
            module_key = ir_builder_canonical_module_key(builder->current_source_module_path);
        }
    }

    const bool split_tu = (builder != nullptr) && (builder->split_app_module_path != nullptr);
    if (!split_tu) {
        if (!module_key || module_key[0] == '\0' || !builder || !builder->module ||
            !builder->module->name || strcmp(module_key, builder->module->name) == 0) {
            return base_name;
        }
    } else if (!module_key || module_key[0] == '\0') {
        return base_name;
    }
    if (!scratch || scratch_size == 0) {
        return base_name;
    }

    int const written = snprintf(scratch, scratch_size, "%s::%s", module_key, base_name);
    if (written <= 0 || (size_t)written >= scratch_size) {
        return base_name;
    }
    return scratch;
}

static const char* ir_builder_format_decl_link_name(IRBuilder* builder, SymbolTable* symbols,
                                                    ASTDecl* declaration, char* scratch,
                                                    size_t scratch_size) {
    if (!declaration || declaration->type != DECL_FUNCTION || !scratch || scratch_size == 0) {
        return nullptr;
    }
    ASTFuncDecl const* function = &declaration->as.func;
    char base[1024];
    size_t length = function->name_length < sizeof(base) - 1 ? function->name_length
                                                              : sizeof(base) - 1;
    memcpy(base, function->name, length);
    base[length] = '\0';
    const Symbol* symbol = symbols ? ir_builder_lookup_function_symbol_for_decl(symbols, declaration)
                             : nullptr;
    if (symbol && symbol->overload_index > 0) {
        char overloaded[1024];
        int const written = snprintf(overloaded, sizeof(overloaded), "%s$overload%u", base,
                                     symbol->overload_index);
        if (written <= 0 || (size_t)written >= sizeof(overloaded)) return nullptr;
        memcpy(base, overloaded, (size_t)written + 1);
    }
    return ir_builder_format_function_link_name(builder, builder->current_source_module_path,
                                                base, scratch, scratch_size);
}

static const char* ir_builder_find_program_module_path(IRBuilder* builder, ASTProgram* program,
                                                       SymbolTable* symbols) {
    if (!builder || !program || !symbols || !builder->module_loader) {
        return nullptr;
    }

    VJModuleLoader* loader = (VJModuleLoader*)builder->module_loader;
    const char* cli_entry_path = module_loader_get_cli_entry_path(loader, program, symbols);
    if (cli_entry_path && cli_entry_path[0] != '\0') {
        return cli_entry_path;
    }

    if (!loader->cache || !loader->cache->module_list) {
        return nullptr;
    }

    for (size_t i = 0; i < loader->cache->module_count; i++) {
        VJModule const* module = loader->cache->module_list[i];
        if (!module || !module->resolved_path || module->resolved_path[0] == '\0') {
            continue;
        }
        if (module->ast == program && module->semantic_symbol_table == symbols) {
            return module->resolved_path;
        }
    }

    return nullptr;
}

static const char* ir_builder_format_global_link_name(IRBuilder* builder, const char* module_key,
                                                      const char* base_name, char* scratch,
                                                      size_t scratch_size) {
    (void)builder;
    if (!base_name || base_name[0] == '\0') {
        return nullptr;
    }
    if (!module_key || module_key[0] == '\0') {
        return base_name;
    }
    if (!scratch || scratch_size == 0) {
        return base_name;
    }

    int const written = snprintf(scratch, scratch_size, "%s::%s", module_key, base_name);
    if (written <= 0 || (size_t)written >= scratch_size) {
        return base_name;
    }
    return scratch;
}

static const char* ir_builder_get_symbol_function_link_name(IRBuilder* builder, const Symbol* sym,
                                                            const char* base_name, char* scratch,
                                                            size_t scratch_size) {
    if (!sym || sym->kind != SYMBOL_FUNCTION) {
        return base_name;
    }
    if (symbol_has_flags(sym, SYMBOL_FLAG_BUILTIN)) {
        return base_name;
    }

    const char* module_key = nullptr;
    if (sym->module_path && sym->module_path[0] != '\0') {
        module_key = sym->module_path;
    } else if (builder && builder->current_source_module_path &&
               builder->current_source_module_path[0] != '\0') {
        module_key = builder->current_source_module_path;
    }

    char overload_name[1024];
    if (sym->overload_index > 0 && base_name &&
        snprintf(overload_name, sizeof(overload_name), "%s$overload%u", base_name,
                 sym->overload_index) > 0) {
        base_name = overload_name;
    }
    return ir_builder_format_function_link_name(builder, module_key, base_name, scratch,
                                                scratch_size);
}

static const char* ir_builder_get_symbol_global_link_name(IRBuilder* builder, const Symbol* sym,
                                                          const char* base_name, char* scratch,
                                                          size_t scratch_size) {
    if (!sym || sym->kind != SYMBOL_VARIABLE) {
        return base_name;
    }

    const char* module_key = nullptr;
    if (sym->module_path && sym->module_path[0] != '\0') {
        module_key = sym->module_path;
    } else if (builder && builder->current_source_module_path &&
               builder->current_source_module_path[0] != '\0') {
        module_key = builder->current_source_module_path;
    }

    return ir_builder_format_global_link_name(builder, module_key, base_name, scratch,
                                              scratch_size);
}

static ASTVarDecl* ir_builder_get_symbol_variable_decl(const Symbol* sym) {
    if (!sym || sym->kind != SYMBOL_VARIABLE) {
        return nullptr;
    }

    ASTDecl* raw_decl = ir_builder_get_symbol_decl(sym);
    if (!raw_decl) {
        return nullptr;
    }

    if (raw_decl->type != DECL_VARIABLE) {
        return nullptr;
    }

    return &raw_decl->as.var;
}

static ASTStructDecl* ir_builder_get_symbol_struct_decl(const Symbol* sym) {
    if (!sym || sym->kind != SYMBOL_STRUCT) {
        return nullptr;
    }

    ASTDecl* raw_decl = ir_builder_get_symbol_decl(sym);
    if (!raw_decl) {
        return nullptr;
    }

    if (raw_decl->type != DECL_STRUCT) {
        return nullptr;
    }

    return &raw_decl->as.struct_decl;
}

static const Symbol* ir_builder_lookup_imported_alias_symbol(SymbolTable* symbols,
                                                        const ASTTypeExpr* alias_base) {
    if (!symbols || !alias_base || alias_base->kind != AST_TYPE_NAMED ||
        !alias_base->as.named.name || alias_base->as.named.length == 0) {
        return nullptr;
    }

    const Symbol* alias_sym = symbol_table_lookup(symbols, alias_base->as.named.name);
    if (alias_sym) {
        return alias_sym;
    }

    char qualified_name[512];
    size_t length = alias_base->as.named.length < sizeof(qualified_name) - 1
                        ? alias_base->as.named.length
                        : sizeof(qualified_name) - 1;
    memcpy(qualified_name, alias_base->as.named.name, length);
    qualified_name[length] = '\0';
    for (size_t i = 0; i + 1 < length; i++) {
        if (qualified_name[i] == '.') {
            if (length >= sizeof(qualified_name) - 1) {
                return nullptr;
            }
            qualified_name[i] = ':';
            memmove(qualified_name + i + 2, qualified_name + i + 1,
                    length - i);
            qualified_name[i + 1] = ':';
            length++;
        }
    }
    qualified_name[length] = '\0';
    return symbol_table_lookup(symbols, qualified_name);
}

static Type* ir_builder_resolve_imported_alias_target_type(IRBuilder* builder,
                                                           SymbolTable* symbols,
                                                           const ASTTypeExpr* declared_type) {
    if (!builder || !symbols || !declared_type ||
        (declared_type->kind != AST_TYPE_APPLIED && declared_type->kind != AST_TYPE_NAMED)) {
        return nullptr;
    }

    const ASTTypeExpr* alias_base = declared_type->kind == AST_TYPE_APPLIED
                                        ? declared_type->as.applied.base
                                        : declared_type;
    if (!alias_base || alias_base->kind != AST_TYPE_NAMED) {
        return nullptr;
    }
    Symbol const* alias_sym = ir_builder_lookup_imported_alias_symbol(symbols, alias_base);
    if (!alias_sym || alias_sym->kind != SYMBOL_TYPE_ALIAS || !alias_sym->module_path ||
        !builder->module_loader) {
        return nullptr;
    }

    VJModule const* owner_module = module_loader_resolve_imported_symbol_owner(
        static_cast<VJModuleLoader*>(builder->module_loader), alias_sym,
        builder->current_source_module_path, nullptr);
    SymbolTable const* owner_symbols = ir_module_semantic_symbols_for_lookup(builder, owner_module);
    if (!owner_symbols) {
        return nullptr;
    }

    const char* alias_lookup_name =
        alias_sym->link_name && alias_sym->link_name[0] != '\0' ? alias_sym->link_name
                                                                : alias_sym->name;
    const Symbol* owner_alias_sym = alias_lookup_name
                                  ? symbol_table_lookup(owner_symbols, alias_lookup_name)
                                  : nullptr;
    ASTDecl const* alias_decl = ir_builder_get_symbol_decl(owner_alias_sym);
    if (!alias_decl || alias_decl->type != DECL_TYPE_ALIAS ||
        !alias_decl->as.type_alias.aliased_type) {
        return nullptr;
    }

    const ASTTypeExpr* target_type = alias_decl->as.type_alias.aliased_type;
    if (target_type->kind == AST_TYPE_APPLIED) {
        target_type = target_type->as.applied.base;
    }
    if (!target_type || target_type->kind != AST_TYPE_NAMED) {
        return nullptr;
    }

    Symbol const* target_sym = symbol_table_lookup(owner_symbols, target_type->as.named.name);
    if (!target_sym || target_sym->kind != SYMBOL_STRUCT || !target_sym->type) {
        return nullptr;
    }
    return type_resolve(target_sym->type);
}

static const Symbol* ir_builder_resolve_imported_alias_member_symbol(
    IRBuilder* builder, SymbolTable* symbols, const ASTTypeExpr* declared_type,
    const char* member_name, size_t member_length, const char** out_module_path) {
    if (out_module_path) {
        *out_module_path = nullptr;
    }
    if (!builder || !symbols || !declared_type || !member_name || member_length == 0 ||
        declared_type->kind != AST_TYPE_APPLIED || !declared_type->as.applied.base ||
        declared_type->as.applied.base->kind != AST_TYPE_NAMED) {
        return nullptr;
    }

    const ASTTypeExpr* alias_base = declared_type->as.applied.base;
    Symbol const* alias_sym = ir_builder_lookup_imported_alias_symbol(symbols, alias_base);
    if (!alias_sym || alias_sym->kind != SYMBOL_TYPE_ALIAS || !alias_sym->module_path ||
        !builder->module_loader) {
        return nullptr;
    }

    VJModule const* owner_module = module_loader_resolve_imported_symbol_owner(
        static_cast<VJModuleLoader*>(builder->module_loader), alias_sym,
        builder->current_source_module_path, nullptr);
    SymbolTable const* owner_symbols = ir_module_semantic_symbols_for_lookup(builder, owner_module);
    if (!owner_symbols) {
        return nullptr;
    }

    const char* alias_lookup_name =
        alias_sym->link_name && alias_sym->link_name[0] != '\0' ? alias_sym->link_name
                                                                : alias_sym->name;
    const Symbol* owner_alias_sym = alias_lookup_name
                                  ? symbol_table_lookup(owner_symbols, alias_lookup_name)
                                  : nullptr;
    ASTDecl const* alias_decl = ir_builder_get_symbol_decl(owner_alias_sym);
    if (!alias_decl || alias_decl->type != DECL_TYPE_ALIAS ||
        !alias_decl->as.type_alias.aliased_type) {
        return nullptr;
    }

    const ASTTypeExpr* target_type = alias_decl->as.type_alias.aliased_type;
    if (target_type->kind == AST_TYPE_APPLIED) {
        target_type = target_type->as.applied.base;
    }
    if (!target_type || target_type->kind != AST_TYPE_NAMED) {
        return nullptr;
    }

    char qualified_name[512];
    int const written = snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                                 (int)target_type->as.named.length, target_type->as.named.name,
                                 (int)member_length, member_name);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
        return nullptr;
    }

    const Symbol* method_sym = symbol_table_lookup(owner_symbols, qualified_name);
    if (method_sym && out_module_path) {
        *out_module_path = alias_sym->module_path;
    }
    return method_sym;
}

static VJModule* ir_compile_imported_func_once(const Symbol* sym, ImportedFuncContext* ctx) {
    IRFunctionProfileScope imported_profile(nullptr, sym ? sym->name : nullptr);
    imported_profile.setKind("imported-function-admission");
    if (!ctx || !ctx->builder || !sym) {
        return nullptr;
    }

    if (!(sym->flags & SYMBOL_FLAG_IMPORTED) || sym->kind != SYMBOL_FUNCTION) {
        return nullptr;
    }

    SymbolTable* symbols_to_use = ctx->symbols;
    VJModule* orig_module = ir_resolve_imported_function_module(sym, ctx, &symbols_to_use);

    const char* base_link_name = ir_builder_get_symbol_link_name(sym);
    char compiled_name_buf[1024];
    const char* link_name;
    if (orig_module && orig_module->resolved_path && orig_module->resolved_path[0] != '\0') {
        link_name = ir_builder_format_function_link_name(
            ctx->builder, orig_module->resolved_path, base_link_name, compiled_name_buf,
            sizeof(compiled_name_buf));
    } else {
        link_name = ir_builder_get_symbol_function_link_name(
            ctx->builder, sym, base_link_name, compiled_name_buf, sizeof(compiled_name_buf));
    }
    if (link_name && ir_function_already_compiled(ctx->builder, link_name)) {
        ir_trace_imported_function("reuse", link_name);
        return orig_module;
    }
    if (link_name && ir_imported_function_compile_in_progress(ctx->builder, link_name)) {
        ir_trace_imported_function("cycle-break", link_name);
        return orig_module;
    }

    ASTDecl* func_decl = ir_resolve_imported_function_decl(sym, orig_module);
    if (!func_decl) {
        return nullptr;
    }

    if (ir_imported_symbol_is_external_link_unit(ctx->builder, sym, orig_module)) {
        return ir_emit_external_imported_function(sym, ctx, orig_module, symbols_to_use,
                                                  func_decl);
    }

    ir_mark_imported_function_compile_in_progress(ctx->builder, link_name);
    ir_trace_imported_function("begin", link_name);

    SymbolTable* saved_symbols = ctx->builder->symbols;
    Scope* saved_symbol_scope = symbols_to_use ? symbols_to_use->current_scope : nullptr;
    IRFunction* saved_current_function = ctx->builder->current_function;
    IRBasicBlock* saved_current_block = ctx->builder->current_block;
    IRBasicBlock* saved_break_target = ctx->builder->break_target;
    IRBasicBlock* saved_continue_target = ctx->builder->continue_target;
    size_t const saved_break_defer_depth = ctx->builder->break_defer_depth;
    size_t const saved_continue_defer_depth = ctx->builder->continue_defer_depth;
    std::vector<IRBuilder::DeferEntry> saved_defer_stack = ctx->builder->defer_stack;
    size_t const saved_block_depth = ctx->builder->block_depth;
    const char* saved_struct_name = ctx->builder->current_struct_name;
    bool const saved_discard_call_result = ctx->builder->discard_call_result;

    if (module_get_ast_for_reuse(orig_module) &&
        ir_module_semantic_symbols_for_lookup(ctx->builder, orig_module)) {
        ir_compile_module_support(ctx->builder, orig_module);
        assert(ir_builder_get_module_phase(ctx->builder, orig_module) >=
                   IR_MODULE_PHASE_EXPORTED_FUNCTIONS &&
               "imported entry-point IR emitted before module support");
        ir_builder_set_module_phase(ctx->builder, orig_module, IR_MODULE_PHASE_ENTRY_POINTS);
    }

    const char* saved_source_module_path = ctx->builder->current_source_module_path;
    ctx->builder->symbols = symbols_to_use ? symbols_to_use : ctx->symbols;
    ctx->builder->current_function = nullptr;
    ctx->builder->current_block = nullptr;
    ctx->builder->break_target = nullptr;
    ctx->builder->continue_target = nullptr;
    ctx->builder->break_defer_depth = 0;
    ctx->builder->continue_defer_depth = 0;
    ctx->builder->defer_stack.clear();
    ctx->builder->block_depth = 0;
    ctx->builder->current_struct_name = nullptr;
    ctx->builder->discard_call_result = false;
    if (orig_module && orig_module->resolved_path) {
        ctx->builder->current_source_module_path = orig_module->resolved_path;
    }
    if (symbols_to_use) {
        if (Scope* global_scope = symbol_table_global_scope(symbols_to_use)) {
            symbols_to_use->current_scope = global_scope;
        }
    }

    ASTFuncDecl* imported_func = &func_decl->as.func;
    const char* saved_func_name = imported_func->name;
    size_t const saved_func_name_length = imported_func->name_length;
    char imported_method_owner[512] = {};
    const char* method_separator = base_link_name ? strrchr(base_link_name, ':') : nullptr;
    const bool is_qualified_method = (method_separator != nullptr) &&
                                     method_separator > base_link_name &&
                                     method_separator[-1] == ':';
    if (is_qualified_method) {
        size_t owner_length = static_cast<size_t>((method_separator - 1) - base_link_name);
        if (owner_length >= sizeof(imported_method_owner)) {
            owner_length = sizeof(imported_method_owner) - 1;
        }
        memcpy(imported_method_owner, base_link_name, owner_length);
        imported_method_owner[owner_length] = '\0';
        imported_func->name = base_link_name;
        imported_func->name_length = strlen(base_link_name);
        ctx->builder->current_struct_name = imported_method_owner;
    }

    bool const external_link_unit =
        ir_imported_symbol_is_external_link_unit(ctx->builder, sym, orig_module);
    if (external_link_unit) {
        ctx->builder->emit_external_only = true;
    }
    IRFunction const* func = ir_builder_build_function(ctx->builder, func_decl, symbols_to_use);
    imported_func->name = saved_func_name;
    imported_func->name_length = saved_func_name_length;
    if (external_link_unit) {
        ctx->builder->emit_external_only = false;
    }
    if (symbols_to_use) {
        symbols_to_use->current_scope = saved_symbol_scope;
    }
    ctx->builder->current_function = saved_current_function;
    ctx->builder->current_block = saved_current_block;
    ctx->builder->break_target = saved_break_target;
    ctx->builder->continue_target = saved_continue_target;
    ctx->builder->break_defer_depth = saved_break_defer_depth;
    ctx->builder->continue_defer_depth = saved_continue_defer_depth;
    ctx->builder->defer_stack = std::move(saved_defer_stack);
    ctx->builder->block_depth = saved_block_depth;
    ctx->builder->current_struct_name = saved_struct_name;
    ctx->builder->discard_call_result = saved_discard_call_result;
    ctx->builder->current_source_module_path = saved_source_module_path;
    ctx->builder->symbols = saved_symbols;
    ir_clear_imported_function_compile_in_progress(ctx->builder, link_name);
    ir_trace_imported_function(func ? "complete" : "failed", link_name);
    return func ? orig_module : nullptr;
}

static const Symbol* ir_resolve_module_member_symbol(IRBuilder* builder, const Symbol* module_sym,
                                               const char* member_name,
                                               SymbolTable* fallback_symbols,
                                               Symbol* resolved_member) {
    IRFunctionProfileScope member_profile(nullptr, member_name);
    member_profile.setKind("module-member-resolution");
    if (!module_sym || module_sym->kind != SYMBOL_MODULE || !member_name) {
        return nullptr;
    }

    VJModule const* module = ir_resolve_module_symbol_module(builder, module_sym);
    SymbolTable const* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module);
    if (!module) {
        if (symbol_has_flags(module_sym, SYMBOL_FLAG_BUILTIN) && fallback_symbols) {
            const char* module_path = module_sym->module_path;
            const char* module_name = module_path;
            if (module_name && module_name[0] != '\0') {
                const char* last_dot = strrchr(module_name, '.');
                const char* last_slash = strrchr(module_name, '/');
                const char* segment = module_name;
                if (last_dot && (!last_slash || last_dot > last_slash)) {
                    segment = last_dot + 1;
                } else if (last_slash) {
                    segment = last_slash + 1;
                }

                char native_name[512];
                int const written =
                    snprintf(native_name, sizeof(native_name), "_%s_%s", segment, member_name);
                if (written > 0 && (size_t)written < sizeof(native_name)) {
                    const Symbol* builtin = symbol_table_lookup(fallback_symbols, native_name);
                    if (builtin && builtin->kind == SYMBOL_FUNCTION) {
                        return builtin;
                    }
                }
            }

            const Symbol* builtin = symbol_table_lookup(fallback_symbols, member_name);
            if (builtin && builtin->kind == SYMBOL_FUNCTION &&
                symbol_has_flags(builtin, SYMBOL_FLAG_BUILTIN)) {
                return builtin;
            }
        }
        return nullptr;
    }

    if (module_symbols) {
        if (const Symbol* const semantic_member =
                symbol_table_lookup(module_symbols, member_name)) {
            return semantic_member;
        }
    }

    // The finalized public surface is the export record. Re-exports
    // keep their canonical owner there; the promoted semantic table may not
    // contain a duplicate alias symbol. Resolve the owner declaration directly
    // instead of manufacturing another semantic symbol in the importer.
    if (!builder || !builder->module_loader || !resolved_member) {
        return nullptr;
    }
    VJModuleSymbol const* const exported = module_get_symbol(
        const_cast<VJModule*>(module), member_name, strlen(member_name));
    if (!exported || !exported->is_function || !exported->origin_module_path ||
        !exported->link_name) {
        return nullptr;
    }
    VJModule* const owner =
        module->resolved_path &&
                strcmp(module->resolved_path, exported->origin_module_path) == 0
            ? const_cast<VJModule*>(module)
            : module_loader_get_semantic_ready_module(
                  static_cast<VJModuleLoader*>(builder->module_loader),
                  exported->origin_module_path);
    SymbolTable* const owner_symbols = owner
        ? module_get_semantic_symbols_for_reuse_typed(owner)
        : nullptr;
    const Symbol* const owner_member = owner_symbols
        ? symbol_table_lookup(owner_symbols, exported->link_name)
        : nullptr;
    if (!owner_member || owner_member->kind != SYMBOL_FUNCTION) {
        return nullptr;
    }
    *resolved_member = *owner_member;
    resolved_member->name = exported->name;
    resolved_member->link_name = exported->link_name;
    resolved_member->definition_owner = owner;
    resolved_member->module_path = exported->origin_module_path;
    resolved_member->declaration = exported->declaration
        ? exported->declaration
        : owner_member->declaration;
    return resolved_member;
}

static IRValue* ir_build_module_variable_ref(IRBuilder* builder, VJModule* module,
                                             const char* member_name, size_t member_name_len) {
    if (!builder || !module || !member_name || member_name_len == 0) {
        return nullptr;
    }

    // Materialize the owner's globals before creating an imported reference.  Function
    // imports already take this path through ir_compile_module_support(); variable
    // namespace access must do the same or it creates an uncached duplicate reference.
    if (module_get_ast_for_reuse(module) &&
        ir_module_semantic_symbols_for_lookup(builder, module)) {
        ir_compile_module_support(builder, module);
    }

    VJModuleSymbol const* mod_sym = module_get_symbol(module, member_name, member_name_len);
    if (!mod_sym || !mod_sym->is_variable || !mod_sym->declaration ||
        mod_sym->declaration->type != DECL_VARIABLE) {
        return nullptr;
    }

    ASTVarDecl const* var_decl = &mod_sym->declaration->as.var;
    const Symbol* semantic_sym = nullptr;
    char member_name_buf[256];
    size_t const copy_len = member_name_len < sizeof(member_name_buf) - 1
                                ? member_name_len
                                : sizeof(member_name_buf) - 1;
    memcpy(member_name_buf, member_name, copy_len);
    member_name_buf[copy_len] = '\0';

    if (SymbolTable const* module_symbols =
            ir_module_semantic_symbols_for_lookup(builder, module)) {
        semantic_sym = symbol_table_lookup(module_symbols, member_name_buf);
    }

    if (semantic_sym) {
        if (IRValue* existing = ir_builder_get_symbol_value(builder, semantic_sym)) {
            // The module support pass registers variable declarations as
            // storage pointers. Namespace access is an expression that needs
            // the variable value, not the address. Returning the cached
            // global directly makes the native backend emit a pointer where
            // the call ABI expects the declared scalar type; the interpreter
            // can hide this mistake, but LLVM verification must reject it.
            if (existing->kind == IR_VALUE_GLOBAL &&
                vj::IRValueView{existing}.type().is_pointer()) {
                return build_load(builder, existing);
            }
            return existing;
        }
    }

    if (var_decl->initializer) {
        if (var_decl->initializer->type == EXPR_INTEGER) {
            return ir_value_create_const_int(var_decl->initializer->as.integer_lit.value,
                                             IR_TYPE_I64);
        }
        if (var_decl->initializer->type == EXPR_FLOAT) {
            return ir_value_create_const_float(var_decl->initializer->as.float_lit.value,
                                               IR_TYPE_F64);
        }
        if (var_decl->initializer->type == EXPR_STRING) {
            return ir_builder_get_or_create_string(
                builder, var_decl->initializer->as.string_lit.value,
                var_decl->initializer->as.string_lit.length);
        }
        if (var_decl->initializer->type == EXPR_BOOL) {
            return ir_value_create_const_int(
                var_decl->initializer->as.bool_lit.value ? 1 : 0, IR_TYPE_I1);
        }
    }

    IRValue* external = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!external) {
        return nullptr;
    }
    external->kind = IR_VALUE_GLOBAL;
    external->id = builder->module->next_value_id++;

    char global_link_name_buf[1024];
    const char* global_link_name =
        ir_builder_format_global_link_name(builder, module->resolved_path, member_name_buf,
                                           global_link_name_buf, sizeof(global_link_name_buf));
    external->name = vj_heap_strdup(global_link_name ? global_link_name : member_name_buf);

    IRType* value_type = ir_type_create_primitive(IR_TYPE_I64);
    if (semantic_sym && semantic_sym->type) {
        IRType* resolved_type = ir_builder_ast_type_to_ir(builder, semantic_sym->type);
        if (resolved_type) {
            value_type = resolved_type;
        }
    } else if (var_decl->type_expr) {
        IRType* resolved_type = ir_builder_resolve_type_expr(builder, var_decl->type_expr);
        if (resolved_type) {
            value_type = resolved_type;
        }
    } else if (var_decl->type_name && var_decl->type_name_length > 0) {
        IRType* resolved_type =
            ir_builder_resolve_type_name(builder, var_decl->type_name, var_decl->type_name_length);
        if (resolved_type) {
            value_type = resolved_type;
        }
    }
    external->type = ir_type_create_pointer(value_type);
    return build_load(builder, external); // NOLINT(clang-analyzer-unix.Malloc): build_load transfers ptr ownership to the IR instruction.
}

static const char* ir_module_symbol_origin(IRBuilder* builder, const Symbol* module_sym) {
    if (!module_sym || module_sym->kind != SYMBOL_MODULE) {
        return nullptr;
    }
    if (symbol_has_flags(module_sym, SYMBOL_FLAG_BUILTIN) && module_sym->module_path &&
        module_sym->module_path[0] != '\0') {
        return module_sym->module_path;
    }
    if (builder) {
        VJModule const* module = ir_resolve_module_symbol_module(builder, module_sym);
        if (ir_module_ready_for_lookup(module) && module->resolved_path &&
            module->resolved_path[0] != '\0') {
            return module->resolved_path;
        }
    }
    if (module_sym->module_path && module_sym->module_path[0] != '\0') {
        return module_sym->module_path;
    }
    if (module_sym->module) {
        VJModule const* module = module_sym->module;
        if (ir_module_ready_for_lookup(module) && module->resolved_path &&
            module->resolved_path[0] != '\0') {
            return module->resolved_path;
        }
    }
    return nullptr;
}

static const char* ir_function_symbol_origin(IRBuilder* builder, SymbolTable* symbols,
                                             const Symbol* func_sym, const char* fallback_module_path) {
    if (func_sym && symbol_has_flags(func_sym, SYMBOL_FLAG_BUILTIN) &&
        func_sym->module_path && func_sym->module_path[0] != '\0') {
        return func_sym->module_path;
    }
    if (builder && builder->module_loader && func_sym && func_sym->module_path &&
        func_sym->module_path[0] != '\0') {
        ImportedFuncContext import_ctx = {builder, symbols, builder->module_loader};
        VJModule const* orig_module =
            ir_resolve_imported_function_module(func_sym, &import_ctx, nullptr);
        if (ir_module_ready_for_lookup(orig_module) && orig_module->resolved_path &&
            orig_module->resolved_path[0] != '\0') {
            return orig_module->resolved_path;
        }
    }

    if (func_sym && func_sym->module_path && func_sym->module_path[0] != '\0') {
        return func_sym->module_path;
    }

    return fallback_module_path;
}

static IRCallEffect ir_builder_function_effect(IRBuilder* builder, SymbolTable* symbols,
                                               const Symbol* func_sym) {
    if (!func_sym) {
        return IR_CALL_EFFECT_UNKNOWN;
    }


    if (symbol_has_flags(func_sym, SYMBOL_FLAG_BUILTIN)) {
        if (func_sym->name && strcmp(func_sym->name, "_string_concat") == 0)
            return IR_CALL_EFFECT_STRING_CONCAT;
        switch (vj_net_http_builtin_contract_effect(func_sym->name ? func_sym->name : "")) {
            case VJBuiltinContractEffect::HttpRequestFrameRead:
                return IR_CALL_EFFECT_HTTP_REQUEST_FRAME_READ;
            case VJBuiltinContractEffect::HttpResponseTerminal:
                return IR_CALL_EFFECT_HTTP_RESPONSE_TERMINAL;
            case VJBuiltinContractEffect::Unknown:
                return IR_CALL_EFFECT_UNKNOWN;
        }

        // Builtin symbols may be presented as imported views when referenced
        // through a namespace alias (for example `io.println`). Their owner
        // is the authenticated native contract already in this symbol table,
        // not a source module that needs loader resolution.
        return IR_CALL_EFFECT_UNKNOWN;
    }

    if (!(func_sym->flags & SYMBOL_FLAG_IMPORTED) || !builder || !builder->module_loader ||
        !builder->module_loader->config.std_lib_path) {
        return IR_CALL_EFFECT_UNKNOWN;
    }

    ImportedFuncContext import_ctx = {builder, symbols, builder->module_loader};
    VJModule const* const owner =
        ir_resolve_imported_function_module(func_sym, &import_ctx, nullptr);
    if (!ir_module_ready_for_lookup(owner) || !owner->resolved_path ||
        owner->resolved_path[0] == '\0') {
        return IR_CALL_EFFECT_UNKNOWN;
    }

    std::string_view export_name(func_sym->name ? func_sym->name : "");
    const auto separator = export_name.rfind("::");
    if (separator != std::string_view::npos) export_name.remove_prefix(separator + 2);
    if (export_name == "concat") {
        // The loader accepts a relative stdlib root but canonicalizes owners.
        // Compare canonical identities, never a suffix of the printed link name.
        std::error_code error;
        const auto root = std::filesystem::canonical(
            builder->module_loader->config.std_lib_path, error);
        if (!error && vj_std_string_function_effect_for_trusted_export(
                root.string(), owner->resolved_path, export_name) == VJ_FUNCTION_EFFECT_PURE)
            return IR_CALL_EFFECT_STRING_CONCAT;
    }

    VJBuiltinContractEffect const contract_effect =
        vj_express_function_effect_for_trusted_export(
            builder->module_loader->config.std_lib_path, owner->resolved_path,
            func_sym->name ? func_sym->name : "");
    VJBuiltinContractEffect const net_contract_effect =
        vj_net_function_effect_for_trusted_export(
            builder->module_loader->config.std_lib_path, owner->resolved_path,
            func_sym->name ? func_sym->name : "");
    switch (contract_effect != VJBuiltinContractEffect::Unknown ? contract_effect
                                                                 : net_contract_effect) {
        case VJBuiltinContractEffect::HttpRequestFrameRead:
            return IR_CALL_EFFECT_HTTP_REQUEST_FRAME_READ;
        case VJBuiltinContractEffect::HttpResponseTerminal:
            return IR_CALL_EFFECT_HTTP_RESPONSE_TERMINAL;
        case VJBuiltinContractEffect::Unknown:
            return IR_CALL_EFFECT_UNKNOWN;
    }
    return IR_CALL_EFFECT_UNKNOWN;
}

#ifdef VJ_CPP_PRODUCT_EXECUTION
bool publish_compiler_host_type(IRBuilder* builder, VJModuleLoader* loader,
                                VJCompilerHostType identity) {
    if (!builder || !builder->module) return false;
    const auto* node = vj_compiler_host_type_node(identity);
    if (!node) return false;
    if (node->kind == VJCompilerHostTypeKind::Nominal || node->kind == VJCompilerHostTypeKind::Enum) {
        Type* canonical = vj::semantic::resolve_compiler_host_nominal_type(loader, identity);
        if (!canonical) {
            ir_builder_set_error(builder, "Compiler host nominal owner is not finalized");
            return false;
        }
        IRType* snapshot = ir_builder_ast_type_to_ir(builder, canonical);
        if (!snapshot || snapshot->kind != IR_TYPE_STRUCT || snapshot->nominal_type_arg_count) {
            ir_builder_set_error(builder, "Compiler host nominal snapshot is unsupported");
            return false;
        }
        auto* module = builder->module;
        for (size_t index = 0; index < module->compiler_host_nominal_count; ++index) {
            if (module->compiler_host_nominals[index].type_identity != static_cast<uint32_t>(identity)) continue;
            if (vj_ir_matches_host_type(*module, snapshot, identity)) return true;
            ir_builder_set_error(builder, "Compiler host nominal identity collision");
            return false;
        }
        auto* anchors = static_cast<IRCompilerHostNominal*>(vj_heap_realloc(
            module->compiler_host_nominals,
            (module->compiler_host_nominal_count + 1) * sizeof(IRCompilerHostNominal)));
        if (!anchors) {
            ir_builder_set_error(builder, "Cannot allocate compiler host nominal anchors");
            return false;
        }
        module->compiler_host_nominals = anchors;
        anchors[module->compiler_host_nominal_count++] = {static_cast<uint32_t>(identity), snapshot};
        return true;
    }
    if (node->child != static_cast<VJCompilerHostType>(0) &&
        !publish_compiler_host_type(builder, loader, node->child)) return false;
    for (const auto parameter : node->parameters)
        if (!publish_compiler_host_type(builder, loader, parameter)) return false;
    return true;
}
#endif

static bool ir_builder_publish_compiler_host(IRBuilder* builder, const Symbol* func_sym,
                                             const char* link_name, IRValue* func_ref) {
    IRFunction* declaration = ir_find_compiled_function(builder, link_name);
    if (declaration && declaration->compiler_host_identity != func_sym->compiler_host_identity) {
        ir_builder_set_error(builder, "Compiler host declaration identity collision");
        return false;
    }
    if (func_sym->compiler_host_identity != 0) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
        const auto* contract = vj_compiler_host_contract(
            static_cast<VJCompilerHostIdentity>(func_sym->compiler_host_identity));
        if (!contract || !publish_compiler_host_type(builder, builder->module_loader, contract->result)) {
            ir_builder_set_error(builder, "Cannot publish checked compiler host result contract");
            return false;
        }
        for (const auto parameter : contract->parameters)
            if (!publish_compiler_host_type(builder, builder->module_loader, parameter)) {
                ir_builder_set_error(builder, "Cannot publish checked compiler host parameter contract");
                return false;
            }
        for (const auto dependency : contract->required_nominals)
            if (!publish_compiler_host_type(builder, builder->module_loader, dependency)) {
                ir_builder_set_error(builder, "Cannot publish checked compiler host dependencies");
                return false;
            }
#endif
        if (!symbol_has_flags(func_sym, SYMBOL_FLAG_BUILTIN) || !func_ref->type || func_ref->type->kind != IR_TYPE_FUNCTION ||
            func_ref->type->function.is_variadic) {
            ir_builder_set_error(builder, "Invalid compiler host declaration provenance");
            return false;
        }
        if (declaration) {
            if (declaration->compiler_host_identity != func_sym->compiler_host_identity ||
                !declaration->is_external || !declaration->is_declaration) {
                ir_builder_set_error(builder, "Compiler host declaration identity collision");
                return false;
            }
        } else {
            declaration = ir_function_create(builder->module, link_name, func_ref->type);
            if (!declaration) {
                ir_builder_set_error(builder, "Cannot publish compiler host declaration");
                return false;
            }
            declaration->is_external = true;
            declaration->is_declaration = true;
            declaration->compiler_host_identity = func_sym->compiler_host_identity;
            for (size_t index = 0; index < func_ref->type->function.param_count; ++index) {
                IRValue* parameter = ir_value_create_register(
                    func_ref->type->function.param_types[index], nullptr);
                if (!parameter) {
                    ir_builder_set_error(builder, "Cannot publish compiler host parameter");
                    return false;
                }
                ir_function_add_param(declaration, parameter);
            }
        }
    }

    return true;
}


static IRValue* ir_builder_make_function_ref_from_symbol(IRBuilder* builder, SymbolTable* symbols,
                                                         const Symbol* func_sym, const char* module_key,
                                                         const char* fallback_name) {
    IRFunctionProfileScope call_profile(nullptr, func_sym ? func_sym->name : nullptr);
    call_profile.setKind("call-function-reference");
    if (!builder || !func_sym || func_sym->kind != SYMBOL_FUNCTION) {
        return nullptr;
    }

    const char* base_link_name = ir_builder_get_symbol_link_name(func_sym);
    if (!base_link_name || base_link_name[0] == '\0') {
        base_link_name = fallback_name;
    }

    // Namespace imports of native stdlib functions are represented as imported
    // views, but their canonical callable already exists in the root builtin
    // table (for example `_io_println` or `_math_sqrt`). Rebind that identity
    // before imported-body resolution so IR construction does not hydrate or
    // probe a source module for a function that is implemented natively.
    if ((func_sym->flags & SYMBOL_FLAG_IMPORTED) && symbols && base_link_name &&
        base_link_name[0] == '_') {
        const Symbol* builtin = symbol_table_lookup(symbols, base_link_name);
        if (builtin && builtin->kind == SYMBOL_FUNCTION &&
            symbol_has_flags(builtin, SYMBOL_FLAG_BUILTIN) &&
            (builtin->compiler_host_identity == 0 ||
             func_sym->compiler_host_identity == builtin->compiler_host_identity)) {
            func_sym = builtin;
            base_link_name = ir_builder_get_symbol_link_name(func_sym);
            if (!base_link_name || base_link_name[0] == '\0') {
                base_link_name = fallback_name;
            }
        }
    }

    // Local `mod` declarations are emitted as ordinary functions in the
    // current IR unit. Their semantic symbols are qualified for lookup, but
    // the declaration itself still has the unqualified function name. Keep
    // the runtime link identity aligned with that emitted declaration while
    // leaving imported and struct/impl-qualified functions unchanged.
    if ((!module_key || module_key[0] == '\0') && fallback_name && func_sym->name) {
        const char* separator = strstr(func_sym->name, "::");
        if (separator && separator > func_sym->name && symbols) {
            size_t const owner_len = (size_t)(separator - func_sym->name);
            char owner_name[256];
            if (owner_len < sizeof(owner_name)) {
                memcpy(owner_name, func_sym->name, owner_len);
                owner_name[owner_len] = '\0';
                Symbol const* owner = symbol_table_lookup(symbols, owner_name);
                if (owner && owner->kind == SYMBOL_MODULE) {
                    base_link_name = fallback_name;
                }
            }
        }
    }

    char compiled_name_buf[1024];
    const char* link_name = nullptr;
    if (module_key && module_key[0] != '\0' && !symbol_has_flags(func_sym, SYMBOL_FLAG_BUILTIN)) {
        link_name = ir_builder_format_function_link_name(builder, module_key, base_link_name,
                                                         compiled_name_buf,
                                                         sizeof(compiled_name_buf));
    } else {
        link_name = ir_builder_get_symbol_function_link_name(builder, func_sym, base_link_name,
                                                             compiled_name_buf,
                                                             sizeof(compiled_name_buf));
    }
    if (!link_name || link_name[0] == '\0') {
        link_name = fallback_name;
    }
    if (!link_name || link_name[0] == '\0') {
        return nullptr;
    }
    IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!func_ref) {
        return nullptr;
    }
    func_ref->kind = IR_VALUE_FUNCTION;
    func_ref->name = vj_heap_strdup(link_name);
    func_ref->function_effect = ir_builder_function_effect(builder, symbols, func_sym);
    func_ref->function_effects = func_sym->function_effects;

    IRFunction const* compiled_target = ir_find_compiled_function(builder, link_name);
    if (compiled_target && compiled_target->type) {
        func_ref->type = compiled_target->type;
        if (!ir_builder_publish_compiler_host(builder, func_sym, link_name, func_ref)) return nullptr;
        return func_ref;
    }

    ASTDecl* resolved_func_decl = ir_builder_get_symbol_decl(func_sym);
    SymbolTable* decl_symbols = symbols;
    if ((func_sym->flags & SYMBOL_FLAG_IMPORTED) && builder->module_loader) {
        ImportedFuncContext import_ctx = {builder, symbols, builder->module_loader};
        VJModule* orig_module = ir_resolve_imported_function_module(func_sym, &import_ctx, &decl_symbols);
        ASTDecl* imported_decl = ir_resolve_imported_function_decl(func_sym, orig_module);
        if (imported_decl) {
            resolved_func_decl = imported_decl;
        }
    }

    bool prefer_decl_signature = false;
    IRType* decl_func_type = nullptr;
    if (resolved_func_decl && resolved_func_decl->type == DECL_FUNCTION) {
        ASTFuncDecl const* func_decl = &resolved_func_decl->as.func;
        prefer_decl_signature = ((func_sym->flags & SYMBOL_FLAG_IMPORTED) != 0U) ||
                                ir_func_decl_has_explicit_signature(func_decl);
        decl_func_type =
            ir_builder_make_function_type_from_decl(builder, resolved_func_decl, decl_symbols, func_sym);
    }

    if (prefer_decl_signature && decl_func_type) {
        func_ref->type = decl_func_type;
        return func_ref;
    }

    Type const* best_func_type = func_sym->type;
    if ((func_sym->flags & SYMBOL_FLAG_IMPORTED) && builder->module_loader) {
        Type const* imported_type = ir_builder_try_get_imported_symbol_type(builder, func_sym);
        if (imported_type &&
            vj::TypeView(imported_type).kind() == vj::TypeKindEnum::Function) {
            best_func_type = imported_type;
        }
    }

    const TypeFunction* best_function =
        best_func_type ? vj::TypeView(best_func_type).as_function() : nullptr;
    if (best_function) {
        Type* ret = type_function_return(best_func_type);
        IRType* ret_ir =
            ret ? ir_builder_ast_type_to_ir(builder, ret) : ir_type_create_primitive(IR_TYPE_VOID);
        size_t param_count = best_function->param_count;
        IRType** param_ir_types = nullptr;
        if (param_count > 0) {
            param_ir_types = static_cast<IRType**>(vj_heap_calloc(param_count, sizeof(IRType*)));
            if (param_ir_types) {
                for (size_t i = 0; i < param_count; i++) {
                    Type* param_type = nullptr;
                    if (best_function->param_types) {
                        param_type = best_function->param_types[i];
                    }
                    param_ir_types[i] = param_type ? ir_builder_ast_type_to_ir(builder, param_type)
                                                   : ir_type_create_primitive(IR_TYPE_PTR);
                }
            } else {
                param_count = 0;
            }
        }
        func_ref->type = ir_type_create_function_ex(ret_ir, param_ir_types, param_count,
                                                    best_function->is_variadic);
        if (func_ref->type && vj::IRTypeView{func_ref->type}.function_return_type()) {
            if (!ir_builder_publish_compiler_host(builder, func_sym, link_name, func_ref)) return nullptr;
            return func_ref;
        }
    }

    if (decl_func_type) {
        func_ref->type = decl_func_type;
    } else if (compiled_target && compiled_target->type) {
        func_ref->type = compiled_target->type;
    } else {
        func_ref->type =
            ir_type_create_function(ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    }


    if (!ir_builder_publish_compiler_host(builder, func_sym, link_name, func_ref)) return nullptr;
    return func_ref;
}

static IRValue* ir_builder_make_shallow_function_ref_from_symbol(IRBuilder* builder, const Symbol* func_sym,
                                                                 const char* fallback_name) {
    if (!builder || !func_sym || func_sym->kind != SYMBOL_FUNCTION) {
        return nullptr;
    }

    const char* base_link_name = ir_builder_get_symbol_link_name(func_sym);
    if (!base_link_name || base_link_name[0] == '\0') {
        base_link_name = fallback_name;
    }

    char compiled_name_buf[1024];
    const char* link_name = ir_builder_get_symbol_function_link_name(builder, func_sym,
                                                                     base_link_name,
                                                                     compiled_name_buf,
                                                                     sizeof(compiled_name_buf));
    if (!link_name || link_name[0] == '\0') {
        link_name = fallback_name;
    }
    if (!link_name || link_name[0] == '\0') {
        return nullptr;
    }

    IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!func_ref) {
        return nullptr;
    }
    func_ref->kind = IR_VALUE_FUNCTION;
    func_ref->name = vj_heap_strdup(link_name);
    func_ref->function_effect = ir_builder_function_effect(builder, nullptr, func_sym);
    func_ref->function_effects = func_sym->function_effects;

    const TypeFunction* function_info =
        func_sym->type ? vj::TypeView(func_sym->type).as_function() : nullptr;
    if (function_info) {
        Type* ret = type_function_return(func_sym->type);
        IRType* ret_ir =
            ret ? ir_builder_ast_type_to_ir(builder, ret) : ir_type_create_primitive(IR_TYPE_VOID);
        size_t param_count = function_info->param_count;
        IRType** param_ir_types = nullptr;
        if (param_count > 0) {
            param_ir_types = static_cast<IRType**>(vj_heap_calloc(param_count, sizeof(IRType*)));
            if (param_ir_types) {
                for (size_t i = 0; i < param_count; i++) {
                    Type* param_type = nullptr;
                    if (function_info->param_types) {
                        param_type = function_info->param_types[i];
                    }
                    param_ir_types[i] = param_type ? ir_builder_ast_type_to_ir(builder, param_type)
                                                   : ir_type_create_primitive(IR_TYPE_PTR);
                }
            } else {
                param_count = 0;
            }
        }
        func_ref->type = ir_type_create_function_ex(ret_ir, param_ir_types, param_count,
                                                    function_info->is_variadic);
    } else {
        func_ref->type =
            ir_type_create_function(ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
    }

    if (!ir_builder_publish_compiler_host(builder, func_sym, link_name, func_ref)) return nullptr;
    return func_ref;
}

static Symbol ir_make_imported_function_symbol_view(const Symbol* func_sym, const char* module_key) {
    Symbol imported_view = {};
    if (!func_sym) {
        return imported_view;
    }

    imported_view = *func_sym;
    imported_view.flags |= SYMBOL_FLAG_IMPORTED;
    if (module_key && module_key[0] != '\0') {
        imported_view.module_path = module_key;
    }
    return imported_view;
}

static IRValue* ir_builder_make_module_sibling_function_ref(IRBuilder* builder,
                                                            SymbolTable* symbols,
                                                            const Symbol* func_sym,
                                                            const char* module_path,
                                                            const char* fallback_name) {
    if (!builder || !func_sym || func_sym->kind != SYMBOL_FUNCTION || !module_path ||
        module_path[0] == '\0') {
        return nullptr;
    }

    const char* base_link_name = ir_builder_get_symbol_link_name(func_sym);
    if (!base_link_name || base_link_name[0] == '\0') {
        base_link_name = fallback_name;
    }
    if (!base_link_name || base_link_name[0] == '\0') {
        return nullptr;
    }

    char overloaded_name[1024];
    if (func_sym->overload_index > 0) {
        int const written = snprintf(overloaded_name, sizeof(overloaded_name),
                                     "%s$overload%u", base_link_name,
                                     func_sym->overload_index);
        if (written <= 0 || (size_t)written >= sizeof(overloaded_name)) return nullptr;
        base_link_name = overloaded_name;
    }
    char compiled_name_buf[1024];
    const char* link_name = ir_builder_format_function_link_name(builder, module_path, base_link_name,
                                                                 compiled_name_buf,
                                                                 sizeof(compiled_name_buf));
    if (!link_name || link_name[0] == '\0') {
        return nullptr;
    }

    IRFunction const* compiled = ir_find_compiled_function(builder, link_name);
    if (!compiled || !compiled->type) {
        return nullptr;
    }

    IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!func_ref) {
        return nullptr;
    }
    func_ref->kind = IR_VALUE_FUNCTION;
    func_ref->name = vj_heap_strdup(link_name);
    func_ref->type = compiled->type;
    func_ref->function_effect = ir_builder_function_effect(builder, symbols, func_sym);
    func_ref->function_effects = func_sym->function_effects;
    return func_ref;
}

static IRValue* ir_builder_make_module_sibling_typed_function_ref(IRBuilder* builder,
                                                                  SymbolTable* symbols,
                                                                  const Symbol* func_sym,
                                                                  const char* module_path,
                                                                  const char* fallback_name) {
    if (!builder || !func_sym || func_sym->kind != SYMBOL_FUNCTION) {
        return nullptr;
    }
    return ir_builder_make_function_ref_from_symbol(builder, symbols, func_sym, module_path,
                                                    fallback_name);
}

static ASTFuncDecl* ir_builder_resolve_call_function_decl(IRBuilder* builder,
                                                          SymbolTable* symbols,
                                                          const Symbol* function_symbol) {
    IRFunctionProfileScope call_profile(nullptr, function_symbol ? function_symbol->name : nullptr);
    call_profile.setKind("call-declaration-resolution");
    if (!builder || !function_symbol || function_symbol->kind != SYMBOL_FUNCTION) return nullptr;
    ASTDecl* declaration = ir_builder_get_symbol_decl(function_symbol);
    if ((function_symbol->flags & SYMBOL_FLAG_IMPORTED) && builder->module_loader) {
        ImportedFuncContext import_context = {builder, symbols, builder->module_loader};
        VJModule* module =
            ir_resolve_imported_function_module(function_symbol, &import_context, nullptr);
        ASTDecl* imported = ir_resolve_imported_function_decl(function_symbol, module);
        if (imported) declaration = imported;
    }
    return declaration && declaration->type == DECL_FUNCTION
               ? &declaration->as.func
               : nullptr;
}

static IRValue* ir_builder_wrap_concrete_as_interface(IRBuilder* builder, SymbolTable* symbols,
                                                       Type* target_type, Type* actual_type,
                                                       IRValue* concrete) {
    if (!builder || !symbols || !target_type || !actual_type || !concrete) return nullptr;
    target_type = type_resolve(target_type);
    actual_type = type_resolve(actual_type);
    if (!target_type || !actual_type ||
        vj::TypeView(target_type).kind() != vj::TypeKindEnum::Interface) {
        return nullptr;
    }
    const auto target_view = vj::TypeView(target_type);
    const std::string_view target_name = target_view.name();
    if (!target_name.empty()) {
        Type* canonical_interface = ir_builder_resolve_semantic_type_name(
            builder, symbols, target_name.data(), target_name.size());
        if (canonical_interface &&
            vj::TypeView(type_resolve(canonical_interface)).kind() ==
                vj::TypeKindEnum::Interface) {
            target_type = type_resolve(canonical_interface);
        }
    }
    const auto canonical_target_view = vj::TypeView(target_type);
    if (canonical_target_view.kind() != vj::TypeKindEnum::Interface ||
        vj::TypeView(actual_type).kind() != vj::TypeKindEnum::Struct ||
        !type_struct_implements(actual_type, target_type)) {
        return nullptr;
    }

    const auto interface_methods = canonical_target_view.interface_methods();
    IRValue** methods = !interface_methods.empty()
                            ? static_cast<IRValue**>(vj_heap_calloc(
                                  interface_methods.size(), sizeof(IRValue*)))
                            : nullptr;
    if (!interface_methods.empty() && !methods) {
        ir_builder_set_error(builder, "Failed to allocate interface method table");
        return nullptr;
    }

    const std::string_view struct_name = vj::TypeView(actual_type).name();
    for (size_t method_index = 0; method_index < interface_methods.size(); ++method_index) {
        const TypeInterfaceMethod& method = interface_methods[method_index];
        char qualified_name[512];
        int const written = snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                                     (int)struct_name.size(), struct_name.data(),
                                     (int)method.name_length, method.name ? method.name : "");
        if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
            vj_heap_free(methods);
            ir_builder_set_error(builder, "Invalid interface implementation method name");
            return nullptr;
        }
        const Symbol* method_sym = symbol_table_lookup(symbols, qualified_name);
        if (!method_sym || method_sym->kind != SYMBOL_FUNCTION) {
            vj_heap_free(methods);
            ir_builder_set_error(builder, "Interface implementation method not found: %s",
                                 qualified_name);
            return nullptr;
        }
        methods[method_index] = ir_builder_make_shallow_function_ref_from_symbol(
            builder, method_sym, qualified_name);
        if (!methods[method_index]) {
            vj_heap_free(methods);
            ir_builder_set_error(builder, "Failed to create interface method reference: %s",
                                 qualified_name);
            return nullptr;
        }
    }

    IRType* wrapper_type = ir_builder_ast_type_to_ir(builder, target_type);
    IRInstruction* wrap = ir_inst_create(IR_INTERFACE_WRAP, wrapper_type);
    if (!wrap) {
        vj_heap_free(methods);
        ir_builder_set_error(builder, "Failed to create interface wrapper instruction");
        return nullptr;
    }
    wrap->interface_wrap.interface_id = ir_value_create_const_int(
        (int64_t)type_interface_id(target_type), IR_TYPE_I32);
    wrap->interface_wrap.concrete = concrete;
    wrap->interface_wrap.methods = methods;
    wrap->interface_wrap.method_count = interface_methods.size();
    IRValue* wrapped = ir_builder_create_temp(builder, wrapper_type);
    if (!wrapped) {
        vj_heap_free(wrap->interface_wrap.methods);
        vj_heap_free(wrap);
        ir_builder_set_error(builder, "Failed to create interface wrapper value");
        return nullptr;
    }
    wrap->result = wrapped;
    wrapped->reg.def = wrap;
    ir_block_append_inst(builder->current_block, wrap);
    return wrapped;
}

static bool ir_builder_translate_call_arguments(IRBuilder* builder, ASTCallExpr* call,
                                                SymbolTable* symbols,
                                                ASTParam* params, size_t param_count,
                                                bool is_variadic,
                                                const ASTFuncDecl* generic_decl,
                                                IRValue*** out_args,
                                                size_t* out_arg_count) {
    IRFunctionProfileScope argument_profile(nullptr, nullptr);
    argument_profile.setKind("call-arguments");
    if (!builder || !call || !out_args || !out_arg_count) return false;
    size_t target_count = call->arg_count;
    if (params) {
        size_t const fixed_count = is_variadic && param_count > 0 ? param_count - 1 : param_count;
        target_count = std::max(target_count, fixed_count);
    }

    IRValue** args = target_count > 0
                         ? static_cast<IRValue**>(vj_heap_alloc(target_count * sizeof(IRValue*)))
                         : nullptr;
    if (target_count > 0 && !args) return false;
    for (size_t i = 0; i < target_count; ++i) {
        ASTExpr* argument = i < call->arg_count ? call->arguments[i] : nullptr;
        if (!argument && params && i < param_count) {
            argument = params[i].default_expr;
        }
        if (!argument) {
            ir_builder_set_error(builder,
                                 "Missing argument %zu has no default expression", i + 1);
            vj_heap_free(args);
            return false;
        }
        args[i] = ir_builder_translate_expr(builder, argument, symbols);
        if (!args[i]) {
            vj_heap_free(args);
            return false;
        }

        // Semantic compatibility accepts a concrete struct as an interface argument,
        // but the runtime needs a real wrapper carrying the impl method table. Build
        // that wrapper at the IR boundary instead of passing the raw object through.
        if (params && i < param_count && i < call->arg_count) {
            Type* target_type = nullptr;
            ASTParam const* param = &params[i];
            if (param->type_expr && param->type_expr->kind == AST_TYPE_NAMED) {
                target_type = ir_builder_resolve_semantic_type_name(
                    builder, symbols, param->type_expr->as.named.name,
                    param->type_expr->as.named.length);
            } else if (param->type_expr && param->type_expr->kind == AST_TYPE_APPLIED) {
                target_type = ir_builder_resolve_semantic_type_expr(
                    builder, symbols, param->type_expr);
            } else if (param->type_expr && param->type_expr->kind == AST_TYPE_NULLABLE &&
                       param->type_expr->as.nullable.inner &&
                       (param->type_expr->as.nullable.inner->kind == AST_TYPE_NAMED ||
                        param->type_expr->as.nullable.inner->kind == AST_TYPE_GENERIC_PARAM)) {
                target_type = ir_builder_resolve_semantic_type_name(
                    builder, symbols, param->type_expr->as.nullable.inner->as.named.name,
                    param->type_expr->as.nullable.inner->as.named.length);
            } else if (param->type_name && param->type_name_length > 0) {
                target_type = ir_builder_resolve_semantic_type_name(
                    builder, symbols, param->type_name, param->type_name_length);
            }
            Type* actual_type = ir_builder_get_semantic_expr_type(builder, argument, symbols);
            target_type = target_type ? type_resolve(target_type) : nullptr;
            actual_type = actual_type ? type_resolve(actual_type) : nullptr;

            // A generic parameter is represented as a dynamic ABI value in the
            // unspecialized function, but its interface constraint still owns
            // the call-site conversion. Wrap concrete struct arguments here so
            // constrained member calls receive a real interface value.
            if (generic_decl && target_type &&
                vj::TypeView(target_type).kind() == vj::TypeKindEnum::Var) {
                const char* generic_name = nullptr;
                size_t generic_name_length = 0;
                const ASTTypeExpr* generic_type_expr = param->type_expr;
                if (generic_type_expr && generic_type_expr->kind == AST_TYPE_NULLABLE) {
                    generic_type_expr = generic_type_expr->as.nullable.inner;
                }
                if (generic_type_expr &&
                    (generic_type_expr->kind == AST_TYPE_NAMED ||
                     generic_type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
                    generic_name = generic_type_expr->as.named.name;
                    generic_name_length = generic_type_expr->as.named.length;
                } else if (param->type_name && param->type_name_length > 0) {
                    generic_name = param->type_name;
                    generic_name_length = param->type_name_length;
                }
                if (generic_name) {
                    for (size_t type_index = 0;
                         type_index < generic_decl->type_param_count; ++type_index) {
                        const ASTTypeParam* type_param =
                            &generic_decl->type_params[type_index];
                        if (type_param->name_length != generic_name_length ||
                            memcmp(type_param->name, generic_name, generic_name_length) != 0 ||
                            !type_param->constraint) {
                            continue;
                        }
                        if (type_param->constraint->kind == AST_TYPE_NAMED) {
                            Type* constraint = ir_builder_resolve_semantic_type_name(
                                builder, symbols, type_param->constraint->as.named.name,
                                type_param->constraint->as.named.length);
                            if (constraint) target_type = type_resolve(constraint);
                        } else if (type_param->constraint->kind == AST_TYPE_UNION) {
                            for (size_t variant_index = 0;
                                 variant_index < type_param->constraint->as.union_type.member_count;
                                 ++variant_index) {
                                const ASTTypeExpr* variant =
                                    type_param->constraint->as.union_type.members[variant_index];
                                if (!variant || variant->kind != AST_TYPE_NAMED) continue;
                                Type* candidate = ir_builder_resolve_semantic_type_name(
                                    builder, symbols, variant->as.named.name,
                                    variant->as.named.length);
                                Type* resolved_candidate = candidate ? type_resolve(candidate) : nullptr;
                                if (resolved_candidate &&
                                    vj::TypeView(resolved_candidate).kind() ==
                                        vj::TypeKindEnum::Interface &&
                                    actual_type &&
                                    vj::TypeView(actual_type).kind() == vj::TypeKindEnum::Struct &&
                                    type_struct_implements(actual_type, resolved_candidate)) {
                                    target_type = resolved_candidate;
                                    break;
                                }
                            }
                        }
                        break;
                    }
                }
            }
            const bool interface_candidate =
                target_type && actual_type &&
                vj::TypeView(target_type).kind() == vj::TypeKindEnum::Interface &&
                vj::TypeView(actual_type).kind() == vj::TypeKindEnum::Struct &&
                type_struct_implements(actual_type, target_type);
            if (interface_candidate && !vj::IRValueView{args[i]}.type().is_pointer()) {
                IRValue* wrapped = ir_builder_wrap_concrete_as_interface(
                    builder, symbols, target_type, actual_type, args[i]);
                if (!wrapped) {
                    vj_heap_free(args);
                    return false;
                }
                args[i] = wrapped;
            }
        }
    }
    *out_args = args;
    *out_arg_count = target_count;
    return true;
}

static IRValue* ir_builder_translate_module_sibling_call(IRBuilder* builder, ASTCallExpr* call,
                                                         SymbolTable* symbols,
                                                         const char* callee_name,
                                                         const Symbol* callee_sym,
                                                         bool discard_result) {
    if (!builder || !call || !symbols || !callee_name || !callee_sym ||
        callee_sym->kind != SYMBOL_FUNCTION || !builder->current_source_module_path ||
        builder->current_source_module_path[0] == '\0' ||
        symbol_has_flags(callee_sym, SYMBOL_FLAG_BUILTIN)) {
        return nullptr;
    }

    IRValue* func_ref = ir_builder_make_module_sibling_function_ref(
        builder, symbols, callee_sym, builder->current_source_module_path, callee_name);
    if (!func_ref) {
        func_ref = ir_builder_make_module_sibling_typed_function_ref(
            builder, symbols, callee_sym, builder->current_source_module_path, callee_name);
    }
    if (!func_ref) {
        return nullptr;
    }

    IRValue** args = nullptr;
    size_t arg_count = 0;
    ASTFuncDecl const* function_decl =
        ir_builder_resolve_call_function_decl(builder, symbols, callee_sym);
    if (!ir_builder_translate_call_arguments(
            builder, call, symbols, function_decl ? function_decl->params : nullptr,
            function_decl ? function_decl->param_count : 0,
            function_decl ? function_decl->is_variadic : false,
            function_decl,
            &args, &arg_count)) return nullptr;

    IRValue* result = build_call(builder, func_ref, args, arg_count, discard_result);
    vj_heap_free(args);
    if (!result && !discard_result && !builder->has_error) {
        Type* semantic_return_type = nullptr;
        if (callee_sym->type && type_is_function(callee_sym->type)) {
            semantic_return_type = type_function_return(callee_sym->type);
        }
        Type const* resolved_return_type = semantic_return_type
                                                ? type_resolve(semantic_return_type)
                                                : nullptr;
        if (resolved_return_type &&
            vj::TypeView(resolved_return_type).kind() == vj::TypeKindEnum::Never) {
            // A sibling call returning `never` intentionally has the void IR
            // ABI and no result. The caller's return boundary handles the
            // unreachable continuation; this is not a missing value error.
            return nullptr;
        }
        auto const function_type_view = vj::IRTypeView{func_ref->type};
        auto const return_type_view = function_type_view.function_return_type();
        const char* type_name =
            (function_type_view.is_function() && return_type_view)
                ? ir_builder_ir_type_kind_name(
                      static_cast<IRTypeKind>(return_type_view.kind()))
                : "<unknown>";
        ir_builder_set_error(builder, "Sibling call did not produce a value: %s returns %s",
                             func_ref->name ? func_ref->name : callee_name, type_name);
    }
    return result;
}

static bool ir_program_needs_runtime_init(IRBuilder* builder, ASTProgram* program) {
    if (!builder || !program) {
        return false;
    }

    if (program->stmt_count > 0) {
        return true;
    }

    for (size_t i = 0; i < program->decl_count; i++) {
        if (ir_program_decl_needs_runtime_init(program->declarations[i])) {
            return true;
        }
    }

    return !builder->pending_global_inits.empty();
}

// Publish the module metadata needed by the entry program without compiling
// every imported implementation. This is the source-run equivalent of V8's
// SharedFunctionInfo boundary: imports expose identity, signature, globals,
// and initialization records first; the implementation graph is built when a
// call actually crosses into that module. The full support path remains the
// owner of helper/method/export lowering and is entered on demand.
static void ir_prepare_imported_module_metadata(IRBuilder* builder,
                                                SymbolTable* symbols,
                                                VJModuleLoader* module_loader) {
    if (!builder || !symbols || !module_loader) {
        return;
    }

    std::vector<VJModule*> module_worklist;
    std::vector<VJModule*> scheduled_modules;
    append_imported_module_support_items(builder, &module_worklist, &scheduled_modules, symbols,
                                         module_loader, builder->current_source_module_path);

    for (size_t module_index = 0; module_index < module_worklist.size(); module_index++) {
        VJModule* module = module_worklist[module_index];
        if (!module) {
            continue;
        }
        if (module->semantic_interface_only &&
            !ir_module_is_external_link_unit(builder, module)) {
            module = ir_require_body_complete_module(builder, module);
            if (!module) {
                return;
            }
            module_worklist[module_index] = module;
        }

        ASTProgram* module_program = ir_module_ast_for_metadata(module);
        SymbolTable* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module);
        if (!module_program || !module_symbols) {
            continue;
        }
        if (module->resolved_path && module->resolved_path[0] != '\0') {
            builder->hydrated_module_symbols[module->resolved_path] = module_symbols;
        }

        // Imported public structs are part of the entry artifact's runtime
        // contract even when their method/function bodies remain deferred.
        // This keeps Request/Response and other typed native boundaries
        // registered before the first lazy call, matching V8's separation of
        // function identity metadata from deferred code generation.
        ir_track_module_reflection_types(builder, module_program, module_symbols);

        if (ir_module_is_external_link_unit(builder, module)) {
            continue;
        }

        // Do not mark module support compiled here. A later imported call must
        // still be able to enter ir_compile_module_support and build the full
        // implementation graph exactly once.
        ir_compile_module_globals(builder, module, module_symbols, module_program);
        ir_enqueue_module_global_initializers(builder, module_symbols, module_program);
        append_imported_module_support_items(builder, &module_worklist, &scheduled_modules,
                                             module_symbols, module_loader,
                                             module->resolved_path);
    }
}

static void ir_compile_imported_functions(IRBuilder* builder, SymbolTable* symbols,
                                          VJModuleLoader* module_loader) {
    if (!builder || !symbols) {
        return;
    }
    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_IMPORTED_FUNCTIONS);

    if (builder->transient_lazy_module) {
        return;
    }

    // A split lazy module still owns a qualified function-identity boundary,
    // but it must not eagerly construct every imported implementation graph.
    // The previous split-path exception made transient module publication
    // compile the full imported support closure before the requested body was
    // available. Keep the split path for identity/ownership and use the same
    // metadata-only import preparation as the ordinary lazy entry path.
    if (builder->lazy_function_bodies && !builder->split_app_module_path) {
        // A source entry with deferred bodies must not walk every imported
        // function merely to prepare metadata. The entry's own lazy call
        // boundary resolves and hydrates the owner when execution reaches it.
        // Split workers retain the metadata pass because their qualified
        // module identity is the artifact ownership contract.
        return;
    }
    if (builder->lazy_function_bodies) {
        ir_prepare_imported_module_metadata(builder, symbols, module_loader);
        return;
    }

    std::vector<VJModule*> module_worklist;
    std::vector<VJModule*> scheduled_modules;
    append_imported_module_support_items(builder, &module_worklist, &scheduled_modules, symbols,
                                         module_loader, builder->current_source_module_path);

    for (size_t module_index = 0; module_index < module_worklist.size(); module_index++) {
        VJModule* module = module_worklist[module_index];
        if (!module) {
            continue;
        }
        if (module->semantic_interface_only &&
            !ir_module_is_external_link_unit(builder, module)) {
            module = ir_require_body_complete_module(builder, module);
            if (!module) {
                return;
            }
            module_worklist[module_index] = module;
        }
        ASTProgram const* module_program = module_get_ast_for_reuse(module);
        SymbolTable const* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module);
        if (!module_program || !module_symbols) {
            continue;
        }

        ir_compile_module_support(builder, module);

        append_imported_module_support_items(builder, &module_worklist, &scheduled_modules, module_symbols,
                                             module_loader, module->resolved_path);
    }

}


static void ir_builder_unlink_function(IRBuilder* builder, IRFunction* func) {
    if (!builder || !builder->module || !func) {
        return;
    }

    IRFunction* prev = nullptr;
    IRFunction* cur = builder->module->first_function;
    while (cur && cur != func) {
        prev = cur;
        cur = cur->next;
    }
    if (cur != func) {
        return;
    }

    if (prev) {
        prev->next = cur->next;
    } else {
        builder->module->first_function = cur->next;
    }

    if (builder->module->last_function == cur) {
        builder->module->last_function = prev;
    }

    if (builder->module->function_count > 0) {
        builder->module->function_count--;
    }

    for (auto it = builder->compiled_function_lookup_cache.begin();
         it != builder->compiled_function_lookup_cache.end();) {
        if (it->second == func) {
            it = builder->compiled_function_lookup_cache.erase(it);
        } else {
            ++it;
        }
    }

}

static bool ir_emit_struct_methods(IRBuilder* builder, ASTStructDecl* struct_decl,
                                   SymbolTable* symbols) {
    if (!builder || !struct_decl || !symbols) {
        return true;
    }

    char struct_name_buf[256];
    size_t const sn_len = struct_decl->name_length < sizeof(struct_name_buf) - 1
                              ? struct_decl->name_length
                              : sizeof(struct_name_buf) - 1;
    memcpy(struct_name_buf, struct_decl->name, sn_len);
    struct_name_buf[sn_len] = '\0';

    for (size_t m = 0; m < struct_decl->method_count; m++) {
        ASTDecl* method = struct_decl->methods[m];
        if (!method || method->type != DECL_FUNCTION) {
            continue;
        }

        ASTFuncDecl* func_ast = &method->as.func;
        char qualified_name[512];
        snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", struct_name_buf,
                 (int)func_ast->name_length, func_ast->name);

        const char* orig_name = func_ast->name;
        size_t const orig_len = func_ast->name_length;
        func_ast->name = qualified_name;
        func_ast->name_length = strlen(qualified_name);

        char qualified_struct_name[512];
        if (builder->current_inline_module_prefix[0] != '\0') {
            snprintf(qualified_struct_name, sizeof(qualified_struct_name), "%s::%s",
                     builder->current_inline_module_prefix, struct_name_buf);
            builder->current_struct_name = qualified_struct_name;
        } else {
            builder->current_struct_name = struct_name_buf;
        }
        IRFunction const* func = ir_builder_build_function(builder, method, symbols);
        builder->current_struct_name = nullptr;

        func_ast->name = orig_name;
        func_ast->name_length = orig_len;

        if (!func) {
            // Non-fatal: clear error and continue.
            builder->has_error = false;
            vj_heap_free(builder->error_message);
            builder->error_message = nullptr;
        }
    }

    return true;
}

static bool ir_emit_impl_methods(IRBuilder* builder, ASTImplDecl* impl_decl, SymbolTable* symbols) {
    if (!builder || !impl_decl || !symbols || !impl_decl->type_name ||
        impl_decl->type_name_length == 0) {
        return true;
    }

    char type_name_buf[256];
    size_t const tn_len = impl_decl->type_name_length < sizeof(type_name_buf) - 1
                              ? impl_decl->type_name_length
                              : sizeof(type_name_buf) - 1;
    memcpy(type_name_buf, impl_decl->type_name, tn_len);
    type_name_buf[tn_len] = '\0';

    for (size_t m = 0; m < impl_decl->method_count; m++) {
        ASTDecl* method = impl_decl->methods[m];
        if (!method || method->type != DECL_FUNCTION) {
            continue;
        }

        ASTFuncDecl* func_ast = &method->as.func;
        char qualified_name[512];
        snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", type_name_buf,
                 (int)func_ast->name_length, func_ast->name);

        const char* orig_name = func_ast->name;
        size_t const orig_len = func_ast->name_length;
        func_ast->name = qualified_name;
        func_ast->name_length = strlen(qualified_name);

        builder->current_struct_name = type_name_buf;
        IRFunction const* func = ir_builder_build_function(builder, method, symbols);
        builder->current_struct_name = nullptr;

        func_ast->name = orig_name;
        func_ast->name_length = orig_len;

        if (!func) {
            // Non-fatal: clear error and continue.
            builder->has_error = false;
            vj_heap_free(builder->error_message);
            builder->error_message = nullptr;
        }
    }

    return true;
}

static bool ir_func_decl_has_explicit_self_param(const ASTFuncDecl* func) {
    if (!func || func->param_count == 0 || !func->params) {
        return false;
    }

    const ASTParam* first = &func->params[0];
    return (first->name != nullptr) && first->name_length == 4 &&
           memcmp(first->name, "self", 4) == 0;
}

static void ir_register_global_symbol(IRBuilder* builder, ASTVarDecl* var, SymbolTable* symbols,
                                      IRValue* global) {
    if (!builder || !var || !symbols || !global) {
        return;
    }

    char name_buf[256];
    memcpy(name_buf, var->name, var->name_length);
    name_buf[var->name_length] = '\0';
    const Symbol* sym = symbol_table_lookup(symbols, name_buf);
    if (sym) {
        ir_builder_set_symbol_value(builder, sym, global);
    }
}

static bool ir_eval_const_int_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols, size_t depth,
                                   int64_t* result) {
    if (!expr || !result || depth > 64) return false;
    if (expr->type == EXPR_INTEGER) { *result = expr->as.integer_lit.value; return true; }
    if (expr->type == EXPR_BOOL) { *result = expr->as.bool_lit.value ? 1 : 0; return true; }
    if (expr->type == EXPR_GROUPING) {
        return ir_eval_const_int_expr(builder, expr->as.grouping.expr, symbols, depth + 1, result);
    }
    if (expr->type == EXPR_COMPTIME && !expr->as.comptime.is_block &&
        expr->as.comptime.expr) {
        return ir_eval_const_int_expr(
            builder, expr->as.comptime.expr, symbols, depth + 1, result);
    }
    if (expr->type == EXPR_IDENTIFIER && symbols) {
        char name[256];
        size_t const length = expr->as.identifier.length < sizeof(name) - 1
                                  ? expr->as.identifier.length
                                  : sizeof(name) - 1;
        memcpy(name, expr->as.identifier.name, length);
        name[length] = '\0';
        const Symbol* symbol = symbol_table_lookup(symbols, name);
        ASTVarDecl const* declaration = ir_builder_get_symbol_variable_decl(symbol);
        if (declaration && declaration->binding_kind == ASTBindingKind::AST_BINDING_CONST &&
            ir_eval_const_int_expr(builder, declaration->initializer, symbols,
                                   depth + 1, result)) {
            return true;
        }
        IRValue const* global = symbol ? ir_builder_get_symbol_value(builder, symbol) : nullptr;
        if (global && global->kind == IR_VALUE_GLOBAL) {
            *result = global->constant.i;
            return true;
        }
        return false;
    }
    if (expr->type == EXPR_UNARY) {
        int64_t value = 0;
        if (!ir_eval_const_int_expr(builder, expr->as.unary.operand, symbols, depth + 1, &value)) return false;
        if (expr->as.unary.op == ast_token_kind(TOKEN_MINUS)) {
            *result = (int64_t)(0ULL - (uint64_t)value);
        } else if (expr->as.unary.op == ast_token_kind(TOKEN_PLUS)) {
            *result = value;
        } else if (expr->as.unary.op == ast_token_kind(TOKEN_NOT)) {
            *result = static_cast<int64_t>(value == 0);
        } else if (expr->as.unary.op == ast_token_kind(TOKEN_BIT_NOT)) {
            *result = ~value;
        } else {
            return false;
        }
        return true;
    }
    if (expr->type != EXPR_BINARY) return false;
    int64_t left = 0;
    int64_t right = 0;
    if (!ir_eval_const_int_expr(builder, expr->as.binary.left, symbols, depth + 1, &left) ||
        !ir_eval_const_int_expr(builder, expr->as.binary.right, symbols, depth + 1, &right)) return false;
    switch (expr->as.binary.op) {
        case ast_token_kind(TOKEN_PLUS): *result = (int64_t)((uint64_t)left + (uint64_t)right); return true;
        case ast_token_kind(TOKEN_MINUS): *result = (int64_t)((uint64_t)left - (uint64_t)right); return true;
        case ast_token_kind(TOKEN_STAR): *result = (int64_t)((uint64_t)left * (uint64_t)right); return true;
        case ast_token_kind(TOKEN_SLASH):
            if (right == 0) return false;
            *result = left == INT64_MIN && right == -1 ? INT64_MIN : left / right;
            return true;
        case ast_token_kind(TOKEN_MODULO):
            if (right == 0) return false;
            *result = left == INT64_MIN && right == -1 ? 0 : left % right;
            return true;
        case ast_token_kind(TOKEN_BIT_AND): *result = left & right; return true;
        case ast_token_kind(TOKEN_BIT_OR): *result = left | right; return true;
        case ast_token_kind(TOKEN_BIT_XOR): *result = left ^ right; return true;
        case ast_token_kind(TOKEN_LEFT_SHIFT): *result = (int64_t)((uint64_t)left << ((uint64_t)right & 63)); return true;
        case ast_token_kind(TOKEN_RIGHT_SHIFT): *result = left >> (right & 63); return true;
        case ast_token_kind(TOKEN_EQUAL):
            *result = static_cast<int64_t>(left == right);
            return true;
        case ast_token_kind(TOKEN_NOT_EQUAL):
            *result = static_cast<int64_t>(left != right);
            return true;
        case ast_token_kind(TOKEN_LESS):
            *result = static_cast<int64_t>(left < right);
            return true;
        case ast_token_kind(TOKEN_LESS_EQUAL):
            *result = static_cast<int64_t>(left <= right);
            return true;
        case ast_token_kind(TOKEN_GREATER):
            *result = static_cast<int64_t>(left > right);
            return true;
        case ast_token_kind(TOKEN_GREATER_EQUAL):
            *result = static_cast<int64_t>(left >= right);
            return true;
        case ast_token_kind(TOKEN_AND):
            *result = static_cast<int64_t>((left != 0) && right != 0);
            return true;
        case ast_token_kind(TOKEN_OR):
            *result = static_cast<int64_t>((left != 0) || right != 0);
            return true;
        default: return false;
    }
}

static void ir_set_static_global_initializer(IRBuilder* builder, IRValue* global, ASTVarDecl* var,
                                             SymbolTable* symbols) {
    if (!global || !var || !var->initializer) return;

    int64_t const_int = 0;
    if (var->binding_kind == ASTBindingKind::AST_BINDING_CONST &&
        ir_eval_const_int_expr(builder, var->initializer, symbols, 0, &const_int)) {
        global->constant.i = const_int;
    } else if (var->initializer->type == EXPR_INTEGER) {
        global->constant.i = var->initializer->as.integer_lit.value;
    } else if (var->initializer->type == EXPR_FLOAT) {
        global->constant.f = var->initializer->as.float_lit.value;
    }
}

static bool ir_emit_global_decl(IRBuilder* builder, ASTVarDecl* var, SymbolTable* symbols) {
    if (!builder || !var) {
        return false;
    }

    const Symbol* sym = nullptr;
    if (symbols) {
        char name_buf[256];
        size_t const len =
            var->name_length < sizeof(name_buf) - 1 ? var->name_length : sizeof(name_buf) - 1;
        memcpy(name_buf, var->name, len);
        name_buf[len] = '\0';
        sym = symbol_table_lookup(symbols, name_buf);
        if (sym) {
            IRValue* existing = ir_builder_get_symbol_value(builder, sym);
            if (existing && existing->kind == IR_VALUE_GLOBAL) {
                ir_set_static_global_initializer(builder, existing, var, symbols);
                return true;
            }
        }
    }

    IRType* var_type = nullptr;
    if (sym && sym->type) {
        var_type = ir_builder_ast_type_to_ir(builder, sym->type);
    }
    if (!var_type && var->type_name && var->type_name_length > 0) {
        var_type = ir_builder_resolve_type_name(builder, var->type_name, var->type_name_length);
    }
    if (!var_type) {
        var_type = ir_type_create_primitive(IR_TYPE_I64);
    }

    IRValue* global = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!global) {
        ir_builder_set_error(builder, "Failed to allocate global IR value");
        return false;
    }
    global->kind = IR_VALUE_GLOBAL;
    global->type = ir_type_create_pointer(var_type);

    char global_name_buf[1024];
    const char* module_key = builder->current_source_module_path;
    if ((!module_key || module_key[0] == '\0') && builder->root_source_module_path) {
        module_key = builder->root_source_module_path;
    }
    char name_buf[256];
    size_t const len =
        var->name_length < sizeof(name_buf) - 1 ? var->name_length : sizeof(name_buf) - 1;
    memcpy(name_buf, var->name, len);
    name_buf[len] = '\0';
    const char* global_name = ir_builder_format_global_link_name(
        builder, module_key, name_buf, global_name_buf, sizeof(global_name_buf));
    global->name = vj_heap_strdup(global_name ? global_name : name_buf);
    global->id = builder->module->next_value_id++;

    // Global declarations can be visited once during predeclaration and again
    // during the ordered declaration pass.  The link name is the canonical
    // identity, so register only one IR global for it.
    for (size_t i = 0; i < builder->module->global_count; i++) {
        IRValue* existing = builder->module->globals[i];
        if (!existing || !existing->name || !global->name ||
            strcmp(existing->name, global->name) != 0) {
            continue;
        }
        if (sym) {
            ir_builder_set_symbol_value(builder, sym, existing);
        }
        vj_heap_free(global->name);
        vj_heap_free(global);
        return true;
    }

    ir_set_static_global_initializer(builder, global, var, symbols);

    builder->module->globals = static_cast<IRValue**>(
        vj_heap_realloc(builder->module->globals, (builder->module->global_count + 1) * sizeof(IRValue*)));
    builder->module->globals[builder->module->global_count++] = global;
    if (sym) {
        ir_builder_set_symbol_value(builder, sym, global);
    } else {
        ir_register_global_symbol(builder, var, symbols, global);
    }
    return true;
}

static void ir_builder_track_type(IRBuilder* builder, IRType* type);

static bool ir_emit_top_level_decl(IRBuilder* builder, ASTDecl* decl, SymbolTable* symbols,
                                   bool* has_user_main) {
    if (!builder || !decl || !symbols) {
        return false;
    }

    if (has_user_main && ast_decl_is_named_main(decl)) {
        *has_user_main = true;
    }

    if (decl->type == DECL_FUNCTION) {
        if (decl->as.func.name &&
            builder->excluded_function_name.size() == decl->as.func.name_length &&
            memcmp(builder->excluded_function_name.data(), decl->as.func.name,
                   decl->as.func.name_length) == 0) {
            return true;
        }
        return ir_builder_build_function(builder, decl, symbols) != nullptr;
    }

    if (decl->type == DECL_STRUCT) {
        if (decl->as.struct_decl.name && decl->as.struct_decl.name_length > 0) {
            char name[256];
            size_t const length = decl->as.struct_decl.name_length < sizeof(name) - 1
                                      ? decl->as.struct_decl.name_length
                                      : sizeof(name) - 1;
            memcpy(name, decl->as.struct_decl.name, length);
            name[length] = '\0';
            const Symbol* symbol = symbol_table_lookup(symbols, name);
            if (symbol && symbol->type) {
                IRType* reflected = ir_builder_ast_type_to_ir(builder, symbol->type);
                if (reflected) {
                    reflected->metadata_declaration = &decl->as.struct_decl;
                    reflected->metadata_owner_declaration = decl;
                    ir_builder_track_type(builder, reflected);
                }
            }
        }
        return ir_emit_struct_methods(builder, &decl->as.struct_decl, symbols);
    }

    if (decl->type == DECL_IMPL) {
        return ir_emit_impl_methods(builder, &decl->as.impl, symbols);
    }

    if (decl->type == DECL_INTERFACE || decl->type == DECL_ENUM) {
        const char* name = decl->type == DECL_INTERFACE
                               ? decl->as.interface_decl.name
                               : decl->as.enum_decl.name;
        size_t name_length = decl->type == DECL_INTERFACE
                                 ? decl->as.interface_decl.name_length
                                 : decl->as.enum_decl.name_length;
        if (name && name_length > 0) {
            char name_buffer[256];
            size_t const length = name_length < sizeof(name_buffer) - 1
                                      ? name_length
                                      : sizeof(name_buffer) - 1;
            memcpy(name_buffer, name, length);
            name_buffer[length] = '\0';
            const Symbol* symbol = symbol_table_lookup(symbols, name_buffer);
            if (symbol && symbol->type) {
                IRType* reflected = ir_builder_ast_type_to_ir(builder, symbol->type);
                if (reflected) {
                    if (decl->type == DECL_ENUM) {
                        reflected->metadata_kind = static_cast<uint8_t>(VJ_TYPE_ENUM + 1);
                        reflected->metadata_declaration = &decl->as.enum_decl;
                        reflected->metadata_owner_declaration = decl;
                    }
                    ir_builder_track_type(builder, reflected);
                    if (decl->type == DECL_INTERFACE) {
                        const ASTInterfaceDecl* interface_decl = &decl->as.interface_decl;
                        for (size_t field = 0; field < interface_decl->field_count; field++) {
                            if (interface_decl->fields[field].type) {
                                ir_builder_track_type(
                                    builder,
                                    ir_builder_resolve_type_expr(
                                        builder, interface_decl->fields[field].type));
                            }
                        }
                        for (size_t method = 0; method < interface_decl->method_count; method++) {
                            const ASTInterfaceMethod* signature = &interface_decl->methods[method];
                            if (signature->return_type) {
                                ir_builder_track_type(
                                    builder,
                                    ir_builder_resolve_type_expr(builder, signature->return_type));
                            }
                            for (size_t parameter = 0; parameter < signature->param_count; parameter++) {
                                if (signature->params[parameter].type_expr) {
                                    ir_builder_track_type(
                                        builder,
                                        ir_builder_resolve_type_expr(
                                            builder, signature->params[parameter].type_expr));
                                }
                            }
                        }
                    } else {
                        const ASTEnumDecl* enum_decl = &decl->as.enum_decl;
                        for (size_t variant = 0; variant < enum_decl->variant_count; variant++) {
                            const ASTEnumVariant* entry = &enum_decl->variants[variant];
                            if (entry->is_struct_variant) {
                                for (size_t field = 0; field < entry->field_count; field++) {
                                    if (entry->fields[field].type_expr) {
                                        ir_builder_track_type(
                                            builder,
                                            ir_builder_resolve_type_expr(
                                                builder, entry->fields[field].type_expr));
                                    }
                                }
                            } else {
                                for (size_t payload = 0; payload < entry->tuple_type_count; payload++) {
                                    if (entry->tuple_types[payload]) {
                                        ir_builder_track_type(
                                            builder,
                                            ir_builder_resolve_type_expr(
                                                builder, entry->tuple_types[payload]));
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return true;
    }

    if (decl->type == DECL_VARIABLE) {
        return ir_emit_global_decl(builder, &decl->as.var, symbols);
    }

    if (decl->type == DECL_EXPORT && decl->as.export_decl &&
        decl->as.export_decl->kind == EXPORT_DECLARATION &&
        decl->as.export_decl->as.decl.declaration) {
        ASTDecl* inner = decl->as.export_decl->as.decl.declaration;
        if (inner->type == DECL_FUNCTION) {
            if (inner->as.func.name &&
                builder->excluded_function_name.size() == inner->as.func.name_length &&
                memcmp(builder->excluded_function_name.data(), inner->as.func.name,
                       inner->as.func.name_length) == 0) {
                return true;
            }
            return ir_builder_build_function(builder, inner, symbols) != nullptr;
        }
        if (inner->type == DECL_STRUCT) {
            if (inner->as.struct_decl.name && inner->as.struct_decl.name_length > 0) {
                char name[256];
                size_t const length = inner->as.struct_decl.name_length < sizeof(name) - 1
                                          ? inner->as.struct_decl.name_length
                                          : sizeof(name) - 1;
                memcpy(name, inner->as.struct_decl.name, length);
                name[length] = '\0';
                const Symbol* symbol = symbol_table_lookup(symbols, name);
                Type* semantic_type = symbol && symbol->type
                                          ? symbol->type
                                          : ir_builder_resolve_semantic_type_name(
                                                builder, symbols, name, strlen(name));
                if (semantic_type) {
                    IRType* reflected = ir_builder_ast_type_to_ir(builder, semantic_type);
                    if (reflected) {
                        reflected->metadata_declaration = &inner->as.struct_decl;
                        reflected->metadata_owner_declaration = inner;
                        reflected->metadata_visibility = static_cast<uint8_t>(VJ_METADATA_PUBLIC);
                        ir_builder_track_type(builder, reflected);
                    }
                }
            }
            return ir_emit_struct_methods(builder, &inner->as.struct_decl, symbols);
        }
        if (inner->type == DECL_INTERFACE || inner->type == DECL_ENUM) {
            const char* name = inner->type == DECL_INTERFACE
                                   ? inner->as.interface_decl.name
                                   : inner->as.enum_decl.name;
            size_t name_length = inner->type == DECL_INTERFACE
                                     ? inner->as.interface_decl.name_length
                                     : inner->as.enum_decl.name_length;
            if (name && name_length > 0) {
                char name_buffer[256];
                size_t const length = name_length < sizeof(name_buffer) - 1
                                          ? name_length
                                          : sizeof(name_buffer) - 1;
                memcpy(name_buffer, name, length);
                name_buffer[length] = '\0';
                const Symbol* symbol = symbol_table_lookup(symbols, name_buffer);
                Type* semantic_type = symbol && symbol->type
                                          ? symbol->type
                                          : ir_builder_resolve_semantic_type_name(
                                                builder, symbols, name_buffer, length);
                if (semantic_type) {
                    IRType* reflected = ir_builder_ast_type_to_ir(builder, semantic_type);
                    if (reflected) {
                        reflected->metadata_visibility = static_cast<uint8_t>(VJ_METADATA_PUBLIC);
                        if (inner->type == DECL_ENUM) {
                            reflected->metadata_kind = static_cast<uint8_t>(VJ_TYPE_ENUM + 1);
                            reflected->metadata_declaration = &inner->as.enum_decl;
                            reflected->metadata_owner_declaration = inner;
                        }
                        ir_builder_track_type(builder, reflected);
                    }
                }
            }
            return true;
        }
        if (inner->type == DECL_IMPL) {
            return ir_emit_impl_methods(builder, &inner->as.impl, symbols);
        }
        if (inner->type == DECL_VARIABLE) {
            return ir_emit_global_decl(builder, &inner->as.var, symbols);
        }
    }

    switch (decl->type) {
        case DECL_MODULE:
            // Nested modules are namespace containers. Their runtime-bearing
            // children still need to enter the current module's IR artifact.
            {
                char saved_module_prefix[sizeof(builder->current_inline_module_prefix)];
                memcpy(saved_module_prefix, builder->current_inline_module_prefix,
                       sizeof(saved_module_prefix));
                char module_name[256];
                size_t const module_name_len = decl->as.module.name_length < sizeof(module_name) - 1
                                                   ? decl->as.module.name_length
                                                   : sizeof(module_name) - 1;
                memcpy(module_name, decl->as.module.name, module_name_len);
                module_name[module_name_len] = '\0';
                if (saved_module_prefix[0] != '\0') {
                    snprintf(builder->current_inline_module_prefix,
                             sizeof(builder->current_inline_module_prefix), "%s::%s",
                             saved_module_prefix, module_name);
                } else {
                    snprintf(builder->current_inline_module_prefix,
                             sizeof(builder->current_inline_module_prefix), "%s", module_name);
                }
            for (size_t i = 0; i < decl->as.module.decl_count; i++) {
                if (!ir_emit_top_level_decl(builder, decl->as.module.declarations[i], symbols,
                                            has_user_main)) {
                    memcpy(builder->current_inline_module_prefix, saved_module_prefix,
                           sizeof(saved_module_prefix));
                    return false;
                }
            }
                memcpy(builder->current_inline_module_prefix, saved_module_prefix,
                       sizeof(saved_module_prefix));
            return true;
            }

        case DECL_IMPORT:
        case DECL_ENUM:
        case DECL_INTERFACE:
        case DECL_MACRO:
        case DECL_TYPE_ALIAS:
            // These declarations are consumed by module loading, semantic
            // analysis, or macro/type phases and have no standalone IR body.
            return true;

        case DECL_DESTRUCTURE:
            ir_builder_set_error(
                builder,
                "Top-level destructuring declarations are not supported by native IR; "
                "move the binding into a function or use a named global");
            return false;

        case DECL_EXPORT:
            // Named export lists and already-handled wrappers are module
            // metadata; their target declaration is emitted above when present.
            return true;

        case DECL_VARIABLE:
        case DECL_FUNCTION:
        case DECL_STRUCT:
        case DECL_IMPL:
            break;
    }

    ir_builder_set_error(builder, "Unsupported top-level declaration kind in native IR");
    return false;
}

static bool ir_emit_top_level_decls(IRBuilder* builder, ASTProgram* program, SymbolTable* symbols,
                                    bool* has_user_main) {
    if (!builder || !program || !symbols) {
        return false;
    }
    ir_builder_require_program_phase(builder, IR_PROGRAM_PHASE_EXPORTED_FUNCTIONS);
    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_ENTRY_POINTS);

    for (size_t i = 0; i < program->decl_count; i++) {
        if (!ir_emit_top_level_decl(builder, program->declarations[i], symbols, has_user_main)) {
            return false;
        }
    }

    return true;
}

static void ir_track_module_reflection_types(IRBuilder* builder, ASTProgram* program,
                                             SymbolTable* symbols) {
    if (!builder || !program || !symbols) return;
    for (size_t index = 0; index < program->decl_count; index++) {
        ASTDecl* raw = program->declarations[index];
        ASTDecl* target = ir_decl_unwrap_export_declaration(raw);
        if (!target || (target->type != DECL_STRUCT && target->type != DECL_ENUM &&
                        target->type != DECL_INTERFACE)) {
            continue;
        }
        const char* name = nullptr;
        size_t name_length = 0;
        if (target->type == DECL_STRUCT) {
            name = target->as.struct_decl.name;
            name_length = target->as.struct_decl.name_length;
        } else if (target->type == DECL_ENUM) {
            name = target->as.enum_decl.name;
            name_length = target->as.enum_decl.name_length;
        } else {
            name = target->as.interface_decl.name;
            name_length = target->as.interface_decl.name_length;
        }
        if (!name || name_length == 0) continue;
        char name_buffer[256];
        size_t const length = name_length < sizeof(name_buffer) - 1
                                  ? name_length
                                  : sizeof(name_buffer) - 1;
        memcpy(name_buffer, name, length);
        name_buffer[length] = '\0';
        const Symbol* symbol = symbol_table_lookup(symbols, name_buffer);
        Type* semantic_type = symbol && symbol->type
                                  ? symbol->type
                                  : ir_builder_resolve_semantic_type_name(
                                        builder, symbols, name_buffer, length);
        if (!semantic_type) continue;
        IRType* reflected = ir_builder_ast_type_to_ir(builder, semantic_type);
        if (!reflected) continue;
        reflected->metadata_visibility = raw && raw->type == DECL_EXPORT
                                              ? static_cast<uint8_t>(VJ_METADATA_PUBLIC)
                                              : static_cast<uint8_t>(VJ_METADATA_PRIVATE);
        if (target->type == DECL_STRUCT) {
            reflected->metadata_declaration = &target->as.struct_decl;
            reflected->metadata_owner_declaration = target;
        } else if (target->type == DECL_ENUM) {
            reflected->metadata_kind = static_cast<uint8_t>(VJ_TYPE_ENUM + 1);
            reflected->metadata_declaration = &target->as.enum_decl;
            reflected->metadata_owner_declaration = target;
        }
        ir_builder_track_type(builder, reflected);
    }
}

static void ir_track_module_reflection_exports(IRBuilder* builder, VJModule* module,
                                               const SymbolTable* symbols, ASTProgram* program_override) {
    if (!builder || !builder->module) return;
    if (module && module->symbols) for (size_t i = 0; i < module->symbol_count; i++) {
        const VJModuleSymbol* symbol = &module->symbols[i];
        if (!symbol->name || symbol->name_length == 0) {
            continue;
        }
        uint8_t kind = symbol->is_type ? VJ_MODULE_EXPORT_TYPE :
                       (symbol->is_function ? VJ_MODULE_EXPORT_FUNCTION :
                        (symbol->is_variable ? VJ_MODULE_EXPORT_VARIABLE :
                         (symbol->is_module ? VJ_MODULE_EXPORT_MODULE : 255)));
        if (kind == 255) continue;
        const char* owner_module = module->resolved_path && module->resolved_path[0]
                                       ? module->resolved_path : module->name;
        std::string export_key;
        if (ir_find_reflection_export(builder, owner_module, symbol->name,
                                      symbol->name_length, &export_key) != SIZE_MAX) continue;
        IRReflectionExport* entry = ir_append_reflection_export(
            builder, symbol->name, symbol->name_length,
            std::move(export_key));
        if (!entry) return;
        const char* origin_module = symbol->origin_module_path && symbol->origin_module_path[0]
                                         ? symbol->origin_module_path
                                         : (module->resolved_path ? module->resolved_path : module->name);
        const char* origin_name = symbol->link_name && symbol->link_name[0]
                                      ? symbol->link_name
                                      : symbol->name;
        entry->origin_module_name = vj_heap_strdup(origin_module ? origin_module : "");
        entry->origin_name = vj_heap_strdup(origin_name ? origin_name : "");
        entry->owner_module_name = vj_heap_strdup(owner_module ? owner_module : "");
        entry->link_name = vj_heap_strdup(origin_name ? origin_name : "");
        entry->kind = kind;
        entry->visibility = VJ_METADATA_PUBLIC;
        if ((kind == VJ_MODULE_EXPORT_TYPE || kind == VJ_MODULE_EXPORT_VARIABLE) && symbols) {
            char name_buffer[256];
            size_t length = symbol->name_length < sizeof(name_buffer) - 1
                                ? symbol->name_length : sizeof(name_buffer) - 1;
            memcpy(name_buffer, symbol->name, length);
            name_buffer[length] = '\0';
            const Symbol* local = symbol_table_lookup_in_scope(symbols->global_scope, name_buffer);
            entry->semantic_type = local ? local->type : nullptr;
        }
    }

    // The CLI entry module can have its finalized symbol table supplied by a
    // separate semantic pass. Preserve direct exported variables from the AST
    // as well; unlike functions they do not have an IRFunction fallback path.
    ASTProgram* program = program_override ? program_override
                                           : (module ? module_get_ast_for_reuse(module) : nullptr);
    if (!program) return;
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* raw = program->declarations[i];
        ASTDecl* target = ir_decl_unwrap_export_declaration(raw);
        bool exported = raw && raw->type == DECL_EXPORT;
        if (module) exported = exported || ir_module_decl_is_exported_entry(module, raw);
        if (!raw || !exported || !target ||
            target->type != DECL_VARIABLE ||
            !target->as.var.name || target->as.var.name_length == 0) continue;
        const char* name = target->as.var.name;
        size_t name_length = target->as.var.name_length;
        const char* owner_module = module && module->resolved_path && module->resolved_path[0]
                                       ? module->resolved_path
                                       : (module ? module->name : builder->module->name);
        std::string export_key;
        if (ir_find_reflection_export(builder, owner_module, name, name_length,
                                      &export_key) != SIZE_MAX) continue;
        IRReflectionExport* entry = ir_append_reflection_export(
            builder, name, name_length, std::move(export_key));
        if (!entry) return;
        if (entry->name) memcpy(entry->name, name, name_length);
        const char* origin_module = owner_module;
        entry->origin_module_name = vj_heap_strdup(origin_module ? origin_module : "");
        entry->origin_name = vj_heap_strdup(name);
        entry->owner_module_name = vj_heap_strdup(origin_module ? origin_module : "");
        entry->link_name = vj_heap_strdup(name);
        entry->kind = VJ_MODULE_EXPORT_VARIABLE;
        entry->visibility = VJ_METADATA_PUBLIC;
        if (symbols) {
            char name_buffer[256];
            size_t length = name_length < sizeof(name_buffer) - 1
                                ? name_length : sizeof(name_buffer) - 1;
            memcpy(name_buffer, name, length);
            name_buffer[length] = '\0';
            const Symbol* local = symbol_table_lookup_in_scope(symbols->global_scope, name_buffer);
            entry->semantic_type = local ? local->type : nullptr;
        }
    }
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* raw = program->declarations[i];
        if (!raw || raw->type != DECL_EXPORT || !raw->as.export_decl ||
            raw->as.export_decl->kind != EXPORT_ALL_AS) continue;
        const char* name = raw->as.export_decl->as.reexport.alias;
        size_t name_length = raw->as.export_decl->as.reexport.alias_length;
        if (!name || name_length == 0) continue;
        const char* owner_module = module && module->resolved_path && module->resolved_path[0]
                                       ? module->resolved_path
                                       : (module ? module->name : builder->module->name);
        std::string export_key;
        const size_t duplicate_index = ir_find_reflection_export(
            builder, owner_module, name, name_length, &export_key);
        if (duplicate_index != SIZE_MAX) {
            IRReflectionExport* const duplicate_entry =
                &builder->module->reflection_exports[duplicate_index];
            if (duplicate_entry->kind == VJ_MODULE_EXPORT_MODULE) {
                const char* origin = module && module->resolved_path && module->resolved_path[0]
                                         ? module->resolved_path
                                         : (module ? module->name : builder->module->name);
                vj_heap_free(duplicate_entry->origin_module_name);
                duplicate_entry->origin_module_name = vj_heap_strdup(origin ? origin : "");
            }
            continue;
        }
        IRReflectionExport* entry = ir_append_reflection_export(
            builder, name, name_length, std::move(export_key));
        if (!entry) return;
        if (entry->name) memcpy(entry->name, name, name_length);
        const char* origin = module && module->resolved_path && module->resolved_path[0]
                                 ? module->resolved_path
                                 : (module ? module->name : builder->module->name);
        entry->origin_module_name = vj_heap_strdup(origin ? origin : "");
        entry->origin_name = vj_heap_strdup(name);
        entry->owner_module_name = vj_heap_strdup(owner_module ? owner_module : "");
        entry->link_name = vj_heap_strdup(name);
        entry->kind = VJ_MODULE_EXPORT_MODULE;
        entry->visibility = VJ_METADATA_PUBLIC;
    }
}

static bool ir_predeclare_program_globals(IRBuilder* builder, ASTProgram* program,
                                          SymbolTable* symbols) {
    if (!builder || !program || !symbols) {
        return false;
    }

    ir_builder_require_program_phase(builder, IR_PROGRAM_PHASE_IMPORTED_FUNCTIONS);
    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_GLOBALS);

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = ir_decl_unwrap_export_declaration(program->declarations[i]);
        if (!decl || decl->type != DECL_VARIABLE) {
            continue;
        }

        if (!ir_emit_global_decl(builder, &decl->as.var, symbols)) {
            return false;
        }
    }

    return true;
}

static bool ir_program_decl_is_precompilable_local_helper(SymbolTable* symbols, ASTDecl* decl) {
    if (!decl) {
        return false;
    }

    ASTDecl* target = ir_decl_unwrap_export_declaration(decl);
    if (!target || target->type != DECL_FUNCTION || ast_decl_is_named_main(target)) {
        return false;
    }

    if (decl->type == DECL_EXPORT && decl->as.export_decl &&
        decl->as.export_decl->kind == EXPORT_DECLARATION &&
        decl->as.export_decl->as.decl.declaration == target) {
        return false;
    }

    if (target->as.func.is_exported) {
        return false;
    }

    if (ir_func_decl_has_explicit_signature(&target->as.func)) {
        return true;
    }

    Symbol const* func_sym = ir_builder_lookup_function_symbol_for_decl(symbols, target);
    return (func_sym != nullptr) && ir_semantic_function_type_is_concrete(func_sym->type);
}

static bool ir_precompile_program_local_helpers(IRBuilder* builder, ASTProgram* program,
                                                SymbolTable* symbols) {
    if (!builder || !program || !symbols) {
        return false;
    }
    ir_builder_require_program_phase(builder, IR_PROGRAM_PHASE_GLOBALS);
    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_LOCAL_HELPERS);

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (!ir_program_decl_is_precompilable_local_helper(symbols, decl)) {
            continue;
        }

        ASTDecl* target = ir_decl_unwrap_export_declaration(decl);
        if (!target || target->type != DECL_FUNCTION) {
            continue;
        }
        if (target->as.func.name &&
            builder->excluded_function_name.size() == target->as.func.name_length &&
            memcmp(builder->excluded_function_name.data(), target->as.func.name,
                   target->as.func.name_length) == 0) {
            continue;
        }

        if (!ir_builder_build_function(builder, target, symbols)) {
            return false;
        }
    }

    return true;
}

static bool ir_precompile_program_type_methods(IRBuilder* builder, ASTProgram* program,
                                               SymbolTable* symbols) {
    if (!builder || !program || !symbols) {
        return false;
    }
    ir_builder_require_program_phase(builder, IR_PROGRAM_PHASE_LOCAL_HELPERS);

    bool made_progress = true;
    while (made_progress) {
        made_progress = false;

        for (size_t i = 0; i < program->decl_count; i++) {
            ASTDecl* target = ir_decl_unwrap_export_declaration(program->declarations[i]);
            if (!target) {
                continue;
            }

            size_t const before_count = builder->module ? builder->module->function_count : 0;
            if (target->type == DECL_STRUCT) {
                if (!ir_emit_struct_methods(builder, &target->as.struct_decl, symbols)) {
                    return false;
                }
            } else if (target->type == DECL_IMPL) {
                if (!ir_emit_impl_methods(builder, &target->as.impl, symbols)) {
                    return false;
                }
            } else {
                continue;
            }

            if (builder->has_error) {
                return false;
            }

            if (builder->module && builder->module->function_count > before_count) {
                made_progress = true;
            }
        }
    }

    return true;
}

static bool ir_program_decl_is_precompilable_exported_function(SymbolTable* symbols, ASTDecl* decl) {
    if (!decl) {
        return false;
    }

    ASTDecl* target = ir_decl_unwrap_export_declaration(decl);
    if (!target || target->type != DECL_FUNCTION || ast_decl_is_named_main(target)) {
        return false;
    }

    bool is_exported_decl = false;
    if ((decl->type == DECL_EXPORT && decl->as.export_decl &&
         decl->as.export_decl->kind == EXPORT_DECLARATION &&
         decl->as.export_decl->as.decl.declaration == target) ||
        target->as.func.is_exported) {
        is_exported_decl = true;
    }

    if (!is_exported_decl) {
        return false;
    }

    if (ir_func_decl_has_explicit_signature(&target->as.func)) {
        return true;
    }

    Symbol const* func_sym = ir_builder_lookup_function_symbol_for_decl(symbols, target);
    return (func_sym != nullptr) && ir_semantic_function_type_is_concrete(func_sym->type);
}

static bool ir_precompile_program_exported_functions(IRBuilder* builder, ASTProgram* program,
                                                     SymbolTable* symbols) {
    if (!builder || !program || !symbols) {
        return false;
    }
    ir_builder_require_program_phase(builder, IR_PROGRAM_PHASE_LOCAL_HELPERS);
    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_EXPORTED_FUNCTIONS);

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (!ir_program_decl_is_precompilable_exported_function(symbols, decl)) {
            continue;
        }

        ASTDecl* target = ir_decl_unwrap_export_declaration(decl);
        if (!target || target->type != DECL_FUNCTION) {
            continue;
        }
        if (target->as.func.name &&
            builder->excluded_function_name.size() == target->as.func.name_length &&
            memcmp(builder->excluded_function_name.data(), target->as.func.name,
                   target->as.func.name_length) == 0) {
            continue;
        }

        if (!ir_builder_build_function(builder, target, symbols)) {
            return false;
        }
    }

    return true;
}

static IRValue* ir_translate_global_initializer(IRBuilder* builder, IRValue* global,
                                                ASTExpr* expression, SymbolTable* symbols) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
    const IRType* storage = global ? global->type : nullptr;
    IRType* expected = storage && storage->kind == IR_TYPE_PTR
        ? storage->pointer.pointee_type : nullptr;
    if (expression && expression->type == EXPR_NULL && expected &&
        expected->kind == IR_TYPE_NULLABLE) {
        IRInstruction* absent = ir_inst_create(IR_OPTIONAL_NONE, expected);
        if (!absent) {
            ir_builder_set_error(builder, "Cannot allocate optional global initializer");
            return nullptr;
        }
        ir_block_append_inst(builder->current_block, absent);
        IRValue* result = ir_builder_create_temp(builder, expected);
        if (!result) {
            ir_builder_set_error(builder, "Cannot allocate optional global value");
            return nullptr;
        }
        absent->result = result;
        result->reg.def = absent;
        return result;
    }
#else
    (void)global;
#endif
    return ir_builder_translate_expr(builder, expression, symbols);
}

static void ir_emit_pending_module_global_inits(IRBuilder* builder) {
    if (!builder || !builder->current_block) {
        return;
    }

    for (const auto& global_init : builder->pending_global_inits) {
        IRValue* init_val =
            ir_translate_global_initializer(builder, global_init.global,
                                            global_init.initializer, global_init.symbols);
        if (!init_val) {
            continue;
        }

        IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
        store->operand_count = 2;
        store->operands[0] = init_val;
        store->operands[1] = global_init.global;
        ir_block_append_inst(builder->current_block, store);
    }
}

static void ir_emit_program_global_inits(IRBuilder* builder, ASTProgram* program,
                                         SymbolTable* symbols, bool const_only) {
    if (!builder || !program || !symbols || !builder->current_block) {
        return;
    }

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = ir_decl_unwrap_export_declaration(program->declarations[i]);
        if (!decl || decl->type != DECL_VARIABLE) {
            continue;
        }

        ASTVarDecl const* var = &decl->as.var;
        if (!var->initializer) {
            continue;
        }
    if (const_only && var->binding_kind != ASTBindingKind::AST_BINDING_CONST) {
            continue;
        }

        char name_buf[256];
        memcpy(name_buf, var->name, var->name_length);
        name_buf[var->name_length] = '\0';

        char global_name_buf[1024];
        const char* module_key = builder->current_source_module_path;
        if ((!module_key || module_key[0] == '\0') && builder->root_source_module_path) {
            module_key = builder->root_source_module_path;
        }
        const char* qualified_name = ir_builder_format_global_link_name(
            builder, module_key, name_buf, global_name_buf, sizeof(global_name_buf));

        for (size_t g = 0; g < builder->module->global_count; g++) {
            const char* global_name = builder->module->globals[g]->name;
            if (global_name &&
                (strcmp(global_name, name_buf) == 0 ||
                 (qualified_name && strcmp(global_name, qualified_name) == 0))) {
                IRValue* init_val = ir_translate_global_initializer(
                    builder, builder->module->globals[g], var->initializer, symbols);
                if (!init_val) return;
                IRInstruction* store = ir_inst_create(IR_STORE, nullptr);
                store->operand_count = 2;
                store->operands[0] = init_val;
                store->operands[1] = builder->module->globals[g];
                ir_block_append_inst(builder->current_block, store);
                break;
            }
        }
    }
}


static bool ir_emit_split_module_runtime_init(IRBuilder* builder) {
    if (!builder || !builder->split_app_module_path) {
        return false;
    }

    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_RUNTIME_INIT);

    char init_name_buf[1024];
    const char* init_name = ir_builder_format_function_link_name(
        builder, builder->split_app_module_path, "__vj_module_init", init_name_buf,
        sizeof(init_name_buf));
    if (!init_name) {
        ir_builder_set_error(builder, "Failed to format split module init name");
        return false;
    }

    IRType* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType* fn_type = ir_type_create_function(void_type, nullptr, 0);
    IRFunction* init_func = ir_function_create(builder->module, init_name, fn_type);
    if (!init_func) {
        ir_builder_set_error(builder, "Failed to create split module init function");
        return false;
    }

    builder->current_function = init_func;
    IRBasicBlock* entry = ir_builder_create_block(builder, "entry");
    init_func->entry_block = entry;
    init_func->first_block = entry;
    init_func->last_block = entry;
    init_func->block_count = 1;
    builder->current_block = entry;

    ir_emit_pending_module_global_inits(builder);

    IRInstruction* ret_void = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(builder->current_block, ret_void);

    builder->current_function = nullptr;
    builder->current_block = nullptr;
    return true;
}

static bool ir_emit_runtime_init(IRBuilder* builder, ASTProgram* program, SymbolTable* symbols,
                                 bool has_user_main) {
    if (!builder || !program || !symbols) {
        return false;
    }
    ir_builder_require_program_phase(builder, IR_PROGRAM_PHASE_ENTRY_POINTS);
    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_RUNTIME_INIT);

    IRType* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType* main_type = ir_type_create_function(void_type, nullptr, 0);

    const char* generated_prepare_name =
        ast_program_has_function_named(program, "__vj_prepare")
            ? "__vj_generated_prepare"
            : "__vj_prepare";
    IRFunction* prepare_func = ir_function_create(builder->module, generated_prepare_name, main_type);
    if (!prepare_func) {
        ir_builder_set_error(builder, "Failed to create prepare function");
        return false;
    }

    builder->current_function = prepare_func;

    IRBasicBlock* entry = ir_builder_create_block(builder, "entry");
    prepare_func->entry_block = entry;
    prepare_func->first_block = entry;
    prepare_func->last_block = entry;
    prepare_func->block_count = 1;
    builder->current_block = entry;

    ir_emit_pending_module_global_inits(builder);
    ir_emit_program_global_inits(builder, program, symbols, false);

    IRInstruction* prepare_ret_void = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(builder->current_block, prepare_ret_void);

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (has_user_main) {
        auto* user_main = ir_find_compiled_function(builder, "main");
        if (!user_main || !user_main->type || user_main->type->kind != IR_TYPE_FUNCTION ||
            user_main->type->function.param_count != 0) {
            ir_builder_set_error(builder, "Checked product main requires an owned zero-argument signature");
            return false;
        }
        auto* product_entry = ir_function_create(builder->module, "@vj.program.entry", user_main->type);
        if (!product_entry) { ir_builder_set_error(builder, "Cannot allocate checked program entry"); return false; }
        product_entry->is_async = user_main->is_async;
        builder->current_function = product_entry;
        auto* block = ir_builder_create_block(builder, "entry");
        if (!block) return false;
        product_entry->entry_block = product_entry->first_block = product_entry->last_block = block;
        product_entry->block_count = 1; builder->current_block = block;
        auto* preparation = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!preparation) {
            ir_builder_set_error(builder, "Cannot allocate checked preparation reference"); return false;
        }
        preparation->kind = IR_VALUE_FUNCTION; preparation->name = vj_heap_strdup(generated_prepare_name);
        preparation->type = main_type;
        if (!preparation->name) {
            vj_heap_free(preparation);
            ir_builder_set_error(builder, "Cannot name checked preparation reference"); return false;
        }
        build_call(builder, preparation, nullptr, 0, true);
        if (builder->has_error) return false;
        for (size_t i = 0; i < program->stmt_count; ++i)
            if (!ir_builder_translate_stmt(builder, program->statements[i], symbols)) return false;
        auto* main_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!main_ref) {
            ir_builder_set_error(builder, "Cannot allocate checked main reference"); return false;
        }
        main_ref->kind = IR_VALUE_FUNCTION; main_ref->name = vj_heap_strdup(user_main->name);
        main_ref->type = user_main->type;
        if (!main_ref->name) {
            vj_heap_free(main_ref);
            ir_builder_set_error(builder, "Cannot name checked main reference"); return false;
        }
        IRValue* result = build_call(builder, main_ref, nullptr, 0, false);
        IRType* completion = ir_function_completion_type(user_main);
        if (!completion || (completion->kind != IR_TYPE_VOID && !result)) return false;
        if (user_main->is_async) {
            auto* awaited = ir_inst_create(IR_AWAIT, completion);
            if (!awaited || !result) { ir_builder_set_error(builder, "Cannot build checked async program entry"); return false; }
            ir_block_append_inst(builder->current_block, awaited);
            ir_inst_add_operand(awaited, result);
            result = completion->kind == IR_TYPE_VOID ? nullptr : ir_builder_create_temp(builder, completion);
            if (completion->kind != IR_TYPE_VOID && !result) return false;
            awaited->result = result;
            if (result) result->reg.def = awaited;
        }
        build_return(builder, completion->kind == IR_TYPE_VOID ? nullptr : result);
        builder->module->compiler_entry_function = product_entry;
        builder->current_function = nullptr; builder->current_block = nullptr;
        return !builder->has_error;
    }
#endif

    // Keep the historical __vj_init entry contract for ordinary execution,
    // but make its preparation phase independently invocable. This is the
    // compiler boundary required by startup images: __vj_prepare may run at
    // build time, while __vj_init remains the normal process entry.
    IRFunction* init_func = ir_function_create(builder->module, "__vj_init", main_type);
    if (!init_func) {
        ir_builder_set_error(builder, "Failed to create init function");
        return false;
    }
    builder->current_function = init_func;
    entry = ir_builder_create_block(builder, "entry");
    init_func->entry_block = entry;
    init_func->first_block = entry;
    init_func->last_block = entry;
    init_func->block_count = 1;
    builder->current_block = entry;

    IRValue* prepare_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!prepare_ref) {
        ir_builder_set_error(builder, "Failed to allocate prepare function reference");
        return false;
    }
    prepare_ref->kind = IR_VALUE_FUNCTION;
    prepare_ref->name = vj_heap_strdup(generated_prepare_name);
    prepare_ref->type = main_type;
    if (!prepare_ref->name) {
        ir_builder_set_error(builder, "Failed to emit prepare function call");
        return false;
    }
    build_call(builder, prepare_ref, nullptr, 0, true);

    // Source-level top-level statements belong to ordinary process startup,
    // not to the pure preparation phase. Keeping them after the prepare call
    // preserves normal `vj run` semantics while allowing a prepared image to
    // initialize globals without executing listeners or other external work.
    for (size_t i = 0; i < program->stmt_count; i++) {
        ir_builder_translate_stmt(builder, program->statements[i], symbols);
    }

    if (has_user_main && program->stmt_count == 0) {
        IRValue* main_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!main_ref) {
            ir_builder_set_error(builder, "Failed to allocate main function reference");
            return false;
        }
        main_ref->kind = IR_VALUE_FUNCTION;
        char main_name_buf[1024];
        const char* main_name = "main";
        if (builder->split_app_module_path) {
            main_name = ir_builder_format_function_link_name(
                builder, builder->split_app_module_path, "main", main_name_buf,
                sizeof(main_name_buf));
            if (!main_name) {
                ir_builder_set_error(builder, "Failed to resolve split-module main function name");
                vj_heap_free(main_ref);
                return false;
            }
        }
        main_ref->name = vj_heap_strdup(main_name);
        main_ref->type = main_type;
        build_call(builder, main_ref, nullptr, 0, true);
    }

    IRInstruction* ret_void = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(builder->current_block, ret_void);

    builder->current_function = nullptr;
    builder->current_block = nullptr;
    return true;
}

static void ir_compile_bundle_stdlib_closure(IRBuilder* builder) {
    if (!builder || !builder->bundle_object_mode || !builder->module_loader) {
        return;
    }

    VJModuleLoader* loader = (VJModuleLoader*)builder->module_loader;
    VJModule* modules[1024];
    size_t const count = module_loader_collect_ready_modules(loader, modules, 1024);
    for (size_t i = 0; i < count; i++) {
        VJModule* mod = modules[i];
        if (!mod || !mod->resolved_path) {
            continue;
        }
        if (!ir_module_path_is_prebuilt_stdlib(mod->resolved_path)) {
            continue;
        }
        ir_compile_module_support(builder, mod);
    }
}

bool ir_builder_build_program(IRBuilder* builder, ASTProgram* program, SymbolTable* symbols,
                              VJModuleLoader* module_loader) {
    if (!builder || !program || !symbols) {
        return false;
    }
    IRFunctionProfileSession function_profile_session;

    builder->current_program = program;
    builder->module->metadata_declaration = program;

    builder->program_phase = IR_PROGRAM_PHASE_IDLE;
    builder->module_phases.clear();
    builder->compiled_module_support_keys.clear();
    builder->compiled_function_lookup_cache.clear();
    builder->compiling_imported_function_keys.clear();
    builder->pending_global_inits.clear();

    const auto symbols_started = std::chrono::steady_clock::now();
    if (builder->split_app_module_path) {
        builder->worker_root_symbols = symbol_table_clone_for_worker(symbols);
        if (!builder->worker_root_symbols) {
            ir_builder_set_error(builder, "Failed to create isolated module symbol snapshot");
            return false;
        }
        symbols = builder->worker_root_symbols;
    }
    ir_trace_program_phase("symbol-snapshot", symbols_started);
    builder->symbols = symbols;
    builder->module_loader = module_loader;
    builder->root_source_module_path = builder->split_app_module_path
        ? builder->split_app_module_path
        : ir_builder_find_program_module_path(builder, program, symbols);
    if (builder->root_source_module_path && builder->root_source_module_path[0] != '\0') {
        builder->hydrated_module_symbols[builder->root_source_module_path] = symbols;
    }

    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_IMPORTED_FUNCTIONS);
    auto phase_started = std::chrono::steady_clock::now();
    ir_compile_imported_functions(builder, symbols, module_loader);
    if (builder->has_error) return false;
    ir_trace_program_phase("imported-functions", phase_started);
    if (builder->bundle_object_mode) {
        phase_started = std::chrono::steady_clock::now();
        ir_compile_bundle_stdlib_closure(builder);
        ir_trace_program_phase("bundle-stdlib-closure", phase_started);
    }
    phase_started = std::chrono::steady_clock::now();
    if (!ir_predeclare_program_globals(builder, program, symbols)) {
        return false;
    }
    ir_trace_program_phase("predeclare-globals", phase_started);
    // Imported modules execute through their own runtime-init function. Record
    // this module's initializers before emitting that function so imported
    // constants and variables exist when entry code calls into the module.
    if (builder->split_app_module_path && !builder->split_app_is_entry) {
        ir_enqueue_module_global_initializers(builder, symbols, program);
    }
    phase_started = std::chrono::steady_clock::now();
    if (!ir_precompile_program_local_helpers(builder, program, symbols)) {
        return false;
    }
    ir_trace_program_phase("local-helpers", phase_started);
    phase_started = std::chrono::steady_clock::now();
    if (!ir_precompile_program_type_methods(builder, program, symbols)) {
        return false;
    }
    ir_trace_program_phase("type-methods", phase_started);
    phase_started = std::chrono::steady_clock::now();
    if (!ir_precompile_program_exported_functions(builder, program, symbols)) {
        return false;
    }
    ir_trace_program_phase("exported-functions", phase_started);

    phase_started = std::chrono::steady_clock::now();
    if (builder->split_app_module_path || builder->bundle_object_mode) {
        ir_track_module_reflection_types(builder, program, symbols);
        if (module_loader && builder->root_source_module_path) {
            VJModule* root_module = module_loader_get_ready_module(
                static_cast<VJModuleLoader*>(module_loader), builder->root_source_module_path);
            if (root_module) {
                ir_track_module_reflection_exports(builder, root_module, symbols, program);
            }
        }
    }
    ir_trace_program_phase("reflection", phase_started);
    phase_started = std::chrono::steady_clock::now();
    if (program) {
        VJModule* root_module = nullptr;
        if (module_loader && builder->root_source_module_path) {
            root_module = module_loader_get_ready_module(
                static_cast<VJModuleLoader*>(module_loader), builder->root_source_module_path);
        }
        ir_track_module_reflection_exports(builder, root_module, symbols, program);
        if (module_loader) {
            VJModule* ready_modules[1024] = {nullptr};
            size_t ready_count = module_loader_collect_ready_modules(
                static_cast<VJModuleLoader*>(module_loader), ready_modules, 1024);
            for (size_t i = 0; i < ready_count; i++) {
                VJModule* ready = ready_modules[i];
                if (!ready) continue;
                ASTProgram* ready_program = module_get_ast_for_reuse(ready);
                // Export metadata only reads module-level semantic types.
                // Borrow the authoritative table instead of cloning every
                // dependency's scopes into each module's lowering builder.
                const SymbolTable* ready_symbols =
                    module_get_semantic_symbols_for_reuse_typed(ready);
                if (ready_program && ready_symbols) {
                    ir_track_module_reflection_exports(builder, ready, ready_symbols, ready_program);
                }
            }
        }
    }
    ir_trace_program_phase("reflection-exports", phase_started);

    bool has_user_main = false;
    phase_started = std::chrono::steady_clock::now();
    if (builder->split_app_module_path && !builder->split_app_is_entry) {
        ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_ENTRY_POINTS);
        if (!ir_emit_split_module_runtime_init(builder)) {
            return false;
        }
    } else if (!builder->bundle_object_mode) {
        if (!ir_emit_top_level_decls(builder, program, symbols, &has_user_main)) {
            return false;
        }

        if (ir_program_needs_runtime_init(builder, program)) {
            if (!ir_emit_runtime_init(builder, program, symbols, has_user_main)) {
                return false;
            }
        }
    } else {
        ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_ENTRY_POINTS);
    }
    ir_trace_program_phase("entry-points", phase_started);

    ir_finalize_async_call_boundaries(builder->module);
    ir_builder_require_program_phase(builder, IR_PROGRAM_PHASE_ENTRY_POINTS);
    ir_builder_set_program_phase(builder, IR_PROGRAM_PHASE_FINALIZED);

    return !builder->has_error;
}

void ir_builder_set_excluded_function(IRBuilder* builder, const char* function_name,
                                      size_t function_name_length) {
    if (!builder) {
        return;
    }
    if (!function_name || function_name_length == 0) {
        builder->excluded_function_name.clear();
        return;
    }
    builder->excluded_function_name.assign(function_name, function_name_length);
}

void ir_builder_set_lazy_function_bodies(IRBuilder* builder, bool enabled) {
    if (builder) {
        builder->lazy_function_bodies = enabled;
        builder->retain_module_for_lazy = enabled;
    }
}

void ir_builder_set_eager_function_names(IRBuilder* builder,
                                         const char* const* function_names,
                                         size_t function_name_count) {
    if (!builder) return;
    builder->eager_function_names.clear();
    for (size_t index = 0; index < function_name_count; ++index) {
        const char* name = function_names ? function_names[index] : nullptr;
        if (name && name[0] != '\0') {
            builder->eager_function_names.emplace(name);
        }
    }
}

void ir_builder_set_transient_lazy_module(IRBuilder* builder, bool enabled) {
    if (builder) {
        builder->transient_lazy_module = enabled;
    }
}

bool ir_builder_materialize_function_body(IRBuilder* builder, ASTDecl* func_decl,
                                           SymbolTable* symbols) {
    if (!builder || !func_decl || func_decl->type != DECL_FUNCTION) return false;
    if (!symbols) symbols = builder->symbols;
    if (!symbols) return false;
    bool const lazy_enabled = builder->lazy_function_bodies;
    builder->lazy_function_bodies = false;
    builder->materializing_function_body = true;
    IRFunction* result = ir_builder_build_function(builder, func_decl, symbols);
    builder->materializing_function_body = false;
    builder->lazy_function_bodies = lazy_enabled;
    return result && !result->has_lazy_body;
}

bool ir_builder_materialize_function_bodies(IRBuilder* builder, ASTDecl* const* func_decls,
                                            size_t func_decl_count, SymbolTable* symbols) {
    if (!builder || !func_decls || func_decl_count == 0) return false;
    if (!symbols) symbols = builder->symbols;
    if (!symbols) return false;

    // Keep the lazy/materializing mode transition outside the loop.  The
    // provider can therefore promote one module's startup set as one IR
    // transaction instead of repeatedly entering and leaving the singular
    // materialization path for every profile-selected function.
    bool const lazy_enabled = builder->lazy_function_bodies;
    bool const materializing_enabled = builder->materializing_function_body;
    builder->lazy_function_bodies = false;
    builder->materializing_function_body = true;
    for (size_t i = 0; i < func_decl_count; ++i) {
        ASTDecl* func_decl = func_decls[i];
        if (!func_decl || func_decl->type != DECL_FUNCTION) {
            builder->materializing_function_body = materializing_enabled;
            builder->lazy_function_bodies = lazy_enabled;
            return false;
        }
        IRFunction* result = ir_builder_build_function(builder, func_decl, symbols);
        if (!result || result->has_lazy_body) {
            builder->materializing_function_body = materializing_enabled;
            builder->lazy_function_bodies = lazy_enabled;
            return false;
        }
    }
    builder->materializing_function_body = materializing_enabled;
    builder->lazy_function_bodies = lazy_enabled;
    return true;
}

bool ir_builder_materialize_function_by_name(IRBuilder* builder,
                                            const char* function_name,
                                            IRFunction** materialized_function_out) {
    if (materialized_function_out) *materialized_function_out = nullptr;
    if (!builder || !builder->module || !function_name || function_name[0] == '\0') {
        if (builder) ir_builder_set_error(builder, "Invalid deferred IR function identity");
        return false;
    }

    IRFunction* function = ir_find_compiled_function(builder, function_name);
    if (!function) {
        ir_builder_set_error(builder, "Deferred IR function was not registered: %s",
                             function_name);
        return false;
    }
    if (!function->has_lazy_body) {
        if (materialized_function_out) *materialized_function_out = function;
        return true;
    }

    const auto owner_it = builder->lazy_function_owners.find(function);
    if (owner_it == builder->lazy_function_owners.end() ||
        !owner_it->second.declaration || !owner_it->second.symbols) {
        ir_builder_set_error(builder, "Deferred IR function has no stable source owner: %s",
                             function_name);
        return false;
    }
    const IRBuilder::LazyFunctionOwner owner = owner_it->second;
    ASTFuncDecl& ast_function = owner.declaration->as.func;
    const char* const saved_name = ast_function.name;
    const size_t saved_name_length = ast_function.name_length;
    const char* const saved_module_path = builder->current_source_module_path;
    const char* const saved_struct_name = builder->current_struct_name;
    ASTDecl* const saved_materializing_declaration = builder->lazy_materializing_declaration;
    const bool saved_materializing = builder->materializing_function_body;
    ast_function.name = owner.declared_name.c_str();
    ast_function.name_length = owner.declared_name.size();
    builder->current_source_module_path = owner.module_path.empty()
        ? nullptr : owner.module_path.c_str();
    builder->current_struct_name = owner.struct_name.empty()
        ? nullptr : owner.struct_name.c_str();
    builder->lazy_materializing_declaration = owner.declaration;
    builder->materializing_function_body = true;

    IRFunction* materialized = ir_builder_build_function(
        builder, owner.declaration, owner.symbols);

    builder->materializing_function_body = saved_materializing;
    builder->lazy_materializing_declaration = saved_materializing_declaration;
    builder->current_struct_name = saved_struct_name;
    builder->current_source_module_path = saved_module_path;
    ast_function.name = saved_name;
    ast_function.name_length = saved_name_length;

    if (!materialized || materialized->has_lazy_body || builder->has_error) {
        if (!builder->has_error) {
            ir_builder_set_error(builder, "Failed to materialize deferred IR function: %s",
                                 function_name);
        }
        return false;
    }

    // Body generation can add deferred owners and rehash the map. Remove the
    // placeholder owner only after successful generation, by its stable key.
    builder->lazy_function_owners.erase(function);
    if (materialized_function_out) *materialized_function_out = materialized;
    return true;
}

bool ir_builder_materialize_reachable_function_bodies(IRBuilder* builder,
                                                       size_t* materialized_count) {
    if (materialized_count) *materialized_count = 0;
    if (!builder || !builder->module) return false;

    IRFunction* entry = builder->module->compiler_entry_function;
    if (!entry) entry = ir_find_compiled_function(builder, "__vj_init");
    if (!entry) entry = ir_find_compiled_function(builder, "main");
    if (!entry) {
        ir_builder_set_error(builder, "Reachable IR materialization has no product entry");
        return false;
    }

    std::vector<std::string> pending;
    std::unordered_set<std::string> visited;
    pending.emplace_back(entry->name);
    size_t emitted = 0;

    for (size_t cursor = 0; cursor < pending.size(); ++cursor) {
        const std::string function_name = pending[cursor];
        if (!visited.emplace(function_name).second) continue;
        IRFunction* function = ir_find_compiled_function(builder, function_name.c_str());
        if (!function) continue; // Host declarations are resolved by the checked product ABI.

        if (function->has_lazy_body) {
            IRFunction* materialized = nullptr;
            if (!ir_builder_materialize_function_by_name(
                    builder, function_name.c_str(), &materialized)) return false;
            ++emitted;
            function = materialized;
        }

        const auto retain_function = [&](const IRValue* value) {
            if (value && value->kind == IR_VALUE_FUNCTION && value->name &&
                value->name[0] != '\0') {
                pending.emplace_back(value->name);
            }
        };
        for (IRBasicBlock* block = function->first_block; block; block = block->next) {
            for (IRInstruction* instruction = block->first_inst; instruction;
                 instruction = instruction->next) {
                for (size_t index = 0; index < instruction->operand_count; ++index)
                    retain_function(instruction->operands[index]);
                if (instruction->opcode == IR_CALL) {
                    retain_function(instruction->call.function);
                    for (size_t index = 0; index < instruction->call.arg_count; ++index)
                        retain_function(instruction->call.args[index]);
                } else if (instruction->opcode == IR_PHI) {
                    for (size_t index = 0; index < instruction->phi.incoming_count; ++index)
                        retain_function(instruction->phi.values[index]);
                }
            }
        }
    }

    if (materialized_count) *materialized_count = emitted;
    return !builder->has_error;
}

SymbolTable* ir_builder_get_hydrated_module_symbols(IRBuilder* builder,
                                                     const char* module_path) {
    if (!builder || !module_path || module_path[0] == '\0') {
        return nullptr;
    }
    const auto it = builder->hydrated_module_symbols.find(module_path);
    return it == builder->hydrated_module_symbols.end() ? nullptr : it->second;
}

static bool ir_func_type_param_matches(const ASTFuncDecl* func, const char* name,
                                       size_t length) {
    if (!func || !name) return false;
    for (size_t i = 0; i < func->type_param_count; i++) {
        const ASTTypeParam* param = &func->type_params[i];
        if (param->name_length == length && memcmp(param->name, name, length) == 0) {
            return true;
        }
    }
    return false;
}

static IRType* ir_builder_resolve_func_type_expr(IRBuilder* builder, const ASTFuncDecl* func,
                                                  const ASTTypeExpr* type_expr) {
    if (!type_expr) return ir_type_create_primitive(IR_TYPE_VOID);
    // A parser-bound generic parameter is already an explicit AST type kind.
    // Preserve its dynamic ABI even when an impl method's generic metadata is
    // being compiled through a qualified owner name and the name-table probe
    // cannot find the parameter spelling.
    if (type_expr->kind == AST_TYPE_GENERIC_PARAM) {
        return ir_type_create_primitive(IR_TYPE_ANY);
    }
    if (type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_GENERIC_PARAM) {
        bool is_generic_param = ir_func_type_param_matches(
            func, type_expr->as.named.name, type_expr->as.named.length);
        if (!is_generic_param && builder && builder->current_struct_name && builder->symbols) {
            const Symbol* owner_sym =
                symbol_table_lookup(builder->symbols, builder->current_struct_name);
            ASTStructDecl const* owner_decl =
                owner_sym ? ir_builder_get_symbol_struct_decl(owner_sym) : nullptr;
            if (owner_decl) {
                for (size_t i = 0; i < owner_decl->type_param_count; i++) {
                    if (owner_decl->type_params[i].name_length == type_expr->as.named.length &&
                        memcmp(owner_decl->type_params[i].name, type_expr->as.named.name,
                               type_expr->as.named.length) == 0) {
                        is_generic_param = true;
                        break;
                    }
                }
            }
        }
        if (is_generic_param) {
            return ir_type_create_primitive(IR_TYPE_ANY);
        }
    }
    if (type_expr->kind == AST_TYPE_NULLABLE) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
        return ir_builder_resolve_type_expr(builder, type_expr);
#else
        return ir_type_create_primitive(IR_TYPE_ANY);
#endif
    }
    if (type_expr->kind == AST_TYPE_UNION) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
        return ir_builder_resolve_type_expr(builder, type_expr);
#else
        // A function signature union must retain the tagged dynamic ABI on
        // native fallback paths; selecting the first member loses valid values.
        return ir_type_create_primitive(IR_TYPE_ANY);
#endif
    }
    if (type_expr->kind == AST_TYPE_ARRAY) {
        IRType* element = ir_builder_resolve_func_type_expr(
            builder, func, type_expr->as.array.element_type);
        return ir_builder_declared_array_type(builder, element, type_expr->as.array.size);
    }
    return ir_builder_resolve_type_expr(builder, type_expr);
}

IRFunction* ir_builder_build_function(IRBuilder* builder, ASTDecl* func_decl,
                                      SymbolTable* symbols) {
    if (!builder || !func_decl || func_decl->type != DECL_FUNCTION) {
        ir_builder_set_error(builder, "Invalid function declaration");
        return nullptr;
    }

    // Every type lookup in a function belongs to its defining module, even
    // when module-support emission invokes this builder from an importer's
    // context. Restore the previous owner on every return path.
    struct SymbolOwnerScope {
        IRBuilder* builder;
        SymbolTable* previous;
        ~SymbolOwnerScope() { builder->symbols = previous; }
    } symbol_owner_scope{builder, builder->symbols};
    builder->symbols = symbols;

    // Debug: print function name and symbol table
    ASTFuncDecl const* func = &func_decl->as.func;
    IRFunction* saved_current_function = builder->current_function;
    const ASTFuncDecl* saved_current_ast_function = builder->current_ast_function;
    IRBasicBlock* saved_current_block = builder->current_block;

    // Reset block depth for new function (defer scoping starts at 0)
    builder->block_depth = 0;

    // Enter the function scope for parameter symbol lookup
    // Create null-terminated function name for scope lookup
    char func_name_buf[256];
    size_t func_name_len = func->name_length;
    if (func_name_len >= sizeof(func_name_buf)) {
        func_name_len = sizeof(func_name_buf) - 1;
    }
    memcpy(func_name_buf, func->name, func_name_len);
    func_name_buf[func_name_len] = '\0';

    char const* method_scope_separator = strrchr(func_name_buf, ':');
    if (method_scope_separator && method_scope_separator > func_name_buf &&
        method_scope_separator[-1] == ':') {
        const char* method_scope_name = method_scope_separator + 1;
        memmove(func_name_buf, method_scope_name, strlen(method_scope_name) + 1);
    }

    // Save current scope and enter function scope
    Scope* global_scope = symbol_table_global_scope(symbols);
    Scope* func_scope = nullptr;
    for (Scope* child = global_scope ? global_scope->children : nullptr; child;
         child = child->next_sibling) {
        if (child->type == SCOPE_FUNCTION && child->name &&
            strcmp(child->name, func_name_buf) == 0) {
            func_scope = child;
        }
    }
    Scope* saved_scope = symbols->current_scope;
    if (func_scope) {
        symbols->current_scope = func_scope;
    } else if (global_scope) {
        symbols->current_scope = global_scope;
    }
    size_t const saved_symbol_count = builder->symbol_map.size();
    size_t const saved_local_count = builder->local_vars.size();
    size_t const saved_scope_stack_top = builder->scope_stack_top;

    // Determine return type
    IRType* return_type;
    Symbol const* func_sym = ir_builder_lookup_function_symbol_for_decl(symbols, func_decl);
    if (!builder->current_struct_name && func_sym && func_sym->name) {
        const char* separator = strrchr(func_sym->name, ':');
        if (separator && separator > func_sym->name && separator[-1] == ':') {
            size_t const prefix_len = (size_t)(separator - 1 - func_sym->name);
            if (prefix_len < sizeof(builder->current_inline_module_prefix)) {
                memcpy(builder->current_inline_module_prefix, func_sym->name, prefix_len);
                builder->current_inline_module_prefix[prefix_len] = '\0';
            }
        }
    }
#ifdef VJ_CPP_PRODUCT_EXECUTION
    Type const* checked_signature = func_sym ? type_resolve(func_sym->type) : nullptr;
    if (checked_signature && vj::TypeView(checked_signature).as_function()) {
        return_type = ir_builder_ast_type_to_ir(
            builder, checked_signature->as.function.return_type);
    } else
#endif
    if (func->return_type_expr) {
        return_type = ir_builder_resolve_func_type_expr(builder, func, func->return_type_expr);
    } else if (func->return_type && func->return_type_length > 0) {
        // Resolve type from type name
        return_type =
            ir_builder_resolve_type_name(builder, func->return_type, func->return_type_length);
    } else if (func_sym && ir_semantic_function_type_is_concrete(func_sym->type)) {
        Type const* resolved_func_type = type_resolve(func_sym->type);
        IRType* inferred_return =
            ir_builder_ast_type_to_ir(builder, resolved_func_type->as.function.return_type);
        return_type = inferred_return ? inferred_return : ir_type_create_primitive(IR_TYPE_VOID);
    } else {
        return_type = ir_type_create_primitive(IR_TYPE_VOID);
    }

    // A declaration may spell its return type through a function alias. The
    // textual resolver can conservatively produce the dynamic ABI when the
    // alias is not present in the active symbol table, but the declaration
    // symbol still carries the concrete semantic function signature. Preserve
    // that callable ABI instead of boxing the returned closure as `any`.
    if (return_type && vj::IRTypeView{return_type}.kind() == vj::IRTypeKindEnum::Any && func_sym &&
        ir_semantic_function_type_is_concrete(func_sym->type)) {
        Type const* resolved_func_type = type_resolve(func_sym->type);
        IRType* semantic_return =
            ir_builder_ast_type_to_ir(builder, resolved_func_type->as.function.return_type);
        if (semantic_return && vj::IRTypeView{semantic_return}.kind() !=
                                   vj::IRTypeKindEnum::Any) {
            return_type = semantic_return;
        }
    }


#ifdef VJ_CPP_PRODUCT_EXECUTION
    IRType* callable_return_type = return_type;
    if (func->is_async) {
        const Type* checked = func_sym ? type_resolve(func_sym->type) : nullptr;
        const TypeFunction* signature = checked ? vj::TypeView(checked).as_function() : nullptr;
        callable_return_type = signature
            ? ir_builder_ast_type_to_ir(builder, signature->return_type) : nullptr;
        if (!callable_return_type || callable_return_type->kind != IR_TYPE_TASK ||
            !callable_return_type->task_result) {
            ir_builder_set_error(builder, "Async body requires a checked Task callable signature");
            symbols->current_scope = saved_scope;
            return nullptr;
        }
        return_type = callable_return_type->task_result;
    }
#endif

    // Build parameter types. Methods without an explicit first `self` parameter still
    // need a synthesized receiver slot.
    bool const is_method = (builder->current_struct_name != nullptr);
    bool const synthesize_this_param = is_method && !ir_func_decl_has_explicit_self_param(func);
    size_t const total_param_count = func->param_count + (synthesize_this_param ? 1 : 0);
    IRType** param_types = nullptr;
    if (total_param_count > 0) {
        param_types = static_cast<IRType**>(vj_heap_alloc(total_param_count * sizeof(IRType*)));
        size_t offset = 0;

        // Add an implicit receiver only when the source method does not already spell
        // the receiver as an explicit `self` parameter.
        if (synthesize_this_param) {
            Symbol const* struct_sym = symbol_table_lookup(symbols, builder->current_struct_name);
            IRType* this_type = ir_type_create_primitive(IR_TYPE_I64);  // Default
            if (struct_sym && struct_sym->type) {
                this_type = ir_builder_ast_type_to_ir(builder, struct_sym->type);
            }
            param_types[0] = this_type;
            offset = 1;
        }

        for (size_t i = 0; i < func->param_count; i++) {
            ASTParam const* param = &func->params[i];
            IRType* ir_type = nullptr;
            const Symbol* param_sym = nullptr;
            Type* best_type = nullptr;

#ifdef VJ_CPP_PRODUCT_EXECUTION
            // Parameter ABI belongs to this declaration's checked signature,
            // never to a same-named parameter left in another body scope.
            const auto* signature = checked_signature
                ? vj::TypeView(checked_signature).as_function() : nullptr;
            if (signature && signature->param_count == func->param_count) {
                best_type = signature->param_types[i];
                ir_type = ir_builder_ast_type_to_ir(builder, best_type);
                if (!ir_type) {
                    ir_builder_set_error(builder, "Cannot lower checked function parameter %zu", i + 1);
                    vj_heap_free(param_types);
                    symbols->current_scope = saved_scope;
                    return nullptr;
                }
                param_types[offset + i] = ir_type;
                continue;
            }
#endif

            // Dynamic parameters must retain their boxed ABI.  A parameter
            // name can also resolve to an inferred/local symbol in the body;
            // consulting that symbol first would erase an explicit `any` or
            // `object` annotation into the symbol's fallback integer ABI.
            // Keep the existing symbol-first recovery for statically typed
            // parameters, whose inferred representation may be more precise.
            bool const dynamic_annotation =
                (param->type_name &&
                 ((param->type_name_length == 3 &&
                   strncmp(param->type_name, "any", 3) == 0) ||
                  (param->type_name_length == 6 &&
                   strncmp(param->type_name, "object", 6) == 0))) ||
                (param->type_expr &&
                 (param->type_expr->kind == AST_TYPE_NAMED ||
                  param->type_expr->kind == AST_TYPE_PRIMITIVE) &&
                 param->type_expr->as.named.name &&
                 ((param->type_expr->as.named.length == 3 &&
                   strncmp(param->type_expr->as.named.name, "any", 3) == 0) ||
                  (param->type_expr->as.named.length == 6 &&
                   strncmp(param->type_expr->as.named.name, "object", 6) == 0)));
            if (!ir_type && dynamic_annotation) {
                if (param->type_expr) {
                    ir_type = ir_builder_resolve_type_expr(builder, param->type_expr);
                } else {
                    ir_type = ir_builder_resolve_type_name(builder, param->type_name,
                                                           param->type_name_length);
                }
            }

            // First try to get type from symbol table (most accurate, includes resolved function types)
            if (!ir_type && param->name && param->name_length > 0) {
                char param_name_buf[256];
                size_t const len = param->name_length < sizeof(param_name_buf) - 1
                                       ? param->name_length
                                       : sizeof(param_name_buf) - 1;
                memcpy(param_name_buf, param->name, len);
                param_name_buf[len] = '\0';

                param_sym = symbol_table_lookup(symbols, param_name_buf);
                if (param_sym && param_sym->type) {
                    best_type = param_sym->type;
                    Type* imported_type = ir_builder_try_get_imported_symbol_type(builder, param_sym);
                    if (imported_type && type_has_struct_field_metadata(imported_type) &&
                        !type_has_struct_field_metadata(best_type)) {
                        best_type = imported_type;
                    }
                    ir_type = ir_builder_ast_type_to_ir(builder, best_type);
                }
            }

            // Fallback: resolve from type name string
            if ((!ir_type || ir_type_is_empty_struct(ir_type)) &&
                param->type_expr) {
                ir_type = ir_builder_resolve_func_type_expr(builder, func, param->type_expr);
            }

            if ((!ir_type || ir_type_is_empty_struct(ir_type)) &&
                param->type_name && param->type_name_length > 0) {
                ir_type = ir_builder_resolve_type_name(builder, param->type_name,
                                                       param->type_name_length);
                if (param_sym && (!best_type || !type_has_struct_field_metadata(best_type))) {
                    char type_name_buf[256];
                    size_t const type_len = param->type_name_length < sizeof(type_name_buf) - 1
                                                ? param->type_name_length
                                                : sizeof(type_name_buf) - 1;
                    memcpy(type_name_buf, param->type_name, type_len);
                    type_name_buf[type_len] = '\0';
                    const Symbol* type_sym = symbol_table_lookup(symbols, type_name_buf);
                    if (type_sym && type_sym->type) {
                        Type* imported_type = ir_builder_try_get_imported_symbol_type(builder, type_sym);
                        best_type = imported_type ? imported_type : type_sym->type;
                    }
                }
            }

            if (param->type_expr &&
                (param->type_expr->kind == AST_TYPE_NULLABLE ||
                 param->type_expr->kind == AST_TYPE_UNION ||
                 param->type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
                ir_type = ir_builder_resolve_func_type_expr(builder, func, param->type_expr);
            }

            if (builder->current_struct_name && param->type_name &&
                param->type_name_length > 0 && builder->symbols) {
                const Symbol* owner_sym =
                    symbol_table_lookup(builder->symbols, builder->current_struct_name);
                ASTStructDecl const* owner_decl =
                    owner_sym ? ir_builder_get_symbol_struct_decl(owner_sym) : nullptr;
                if (owner_decl) {
                    size_t generic_name_length = param->type_name_length;
                    if (generic_name_length > 0 &&
                        param->type_name[generic_name_length - 1] == '?') {
                        generic_name_length--;
                    }
                    for (size_t type_param_index = 0;
                         type_param_index < owner_decl->type_param_count; type_param_index++) {
                        ASTTypeParam const* type_param = &owner_decl->type_params[type_param_index];
                        if (type_param->name_length == generic_name_length &&
                            memcmp(type_param->name, param->type_name, generic_name_length) == 0) {
                            ir_type = ir_type_create_primitive(IR_TYPE_ANY);
                            break;
                        }
                    }
                }
            }

            // Default to i64 if no type information
            if (!ir_type) {
                ir_type = ir_type_create_primitive(IR_TYPE_I64);
            }

            param_types[offset + i] = ir_type;
        }
    }

    // Create function type (including any synthesized receiver slot for methods)
    IRType* func_type =
        ir_type_create_function_ex(
#ifdef VJ_CPP_PRODUCT_EXECUTION
            callable_return_type,
#else
            return_type,
#endif
            param_types, total_param_count, func->is_variadic);
    vj_heap_free(param_types);
    // Function signatures are part of the canonical metadata graph as well as
    // the executable function object. Retain the function and every return /
    // parameter edge before bytecode metadata emission, so signature queries
    // never depend on pointer identity from a short-lived compiler wrapper.
    ir_builder_track_type(builder, func_type);

    char raw_func_name_buf[256];
    size_t const raw_func_name_len = func->name_length < sizeof(raw_func_name_buf) - 1
                                         ? func->name_length
                                         : sizeof(raw_func_name_buf) - 1;
    memcpy(raw_func_name_buf, func->name, raw_func_name_len);
    raw_func_name_buf[raw_func_name_len] = '\0';

    if (func_sym && func_sym->overload_index > 0) {
        int const written = snprintf(raw_func_name_buf, sizeof(raw_func_name_buf),
                                     "%.*s$overload%u", (int)func->name_length, func->name,
                                     func_sym->overload_index);
        if (written <= 0 || (size_t)written >= sizeof(raw_func_name_buf)) {
            ir_builder_set_error(builder, "Function overload name is too long");
            return nullptr;
        }
    }

    char qualified_func_name_buf[1024];
    const char* ir_func_name = ir_builder_format_function_link_name(
        builder, builder->current_source_module_path, raw_func_name_buf, qualified_func_name_buf,
        sizeof(qualified_func_name_buf));

    if (!ir_func_name) {
        ir_builder_set_error(builder, "Failed to resolve function name");
        return nullptr;
    }

    if (IRFunction* existing = ir_find_compiled_function(builder, ir_func_name)) {
        if (builder->materializing_function_body && existing->has_lazy_body &&
            (!builder->lazy_materializing_declaration ||
             builder->lazy_materializing_declaration == func_decl)) {
            ir_builder_unlink_function(builder, existing);
        } else if (!existing->is_external && !existing->is_declaration) {
            return existing;
        } else if (builder->emit_external_only || !func->body) {
            return existing;
        } else {
            ir_builder_unlink_function(builder, existing);
        }
    }

    IRFunctionProfileScope function_profile_scope(
        builder->current_source_module_path, ir_func_name);

    // Create IR function
    IRFunction* ir_func = ir_function_create(builder->module, ir_func_name, func_type);
    if (!ir_func) {
        ir_builder_set_error(builder, "Failed to create function");
        return nullptr;
    }
    ir_func->metadata_declaration = func_decl;
    // Struct methods carry visibility on their declaration rather than the
    // top-level export bit. Promote public methods into the same executable
    // export/reflection boundary as public functions.
    ir_func->is_exported = func->is_exported ||
                           (builder->current_struct_name != nullptr &&
                            func_decl->visibility.level == VISIBILITY_PUBLIC);
    // Promise wrappers own the public non-suspending ABI. Their body may call
    // an async continuation and therefore carry an async effect, but that
    // effect belongs to the private body, not to the wrapper's callable
    // contract. Propagating it here creates an impossible target: async flag
    // with the wrapper's scalar completion type.
    ir_func->is_async = !func->is_async_wrapper &&
                        (func->is_async ||
                         (func->was_async && !func->is_async_wrapper) ||
                         (func_sym && vj_function_effect_has(
                                          func_sym->function_effects,
                                          VJ_FUNCTION_EFFECT_ASYNC)));
    ir_func->is_async_wrapper = func->is_async_wrapper;
    ir_func->has_lazy_body = false;
    auto const ir_function_type_view = vj::IRTypeView{ir_func->type};
    auto const ir_function_parameters = ir_function_type_view.function_parameters();

    // Create parameter values and add to function.
    // For synthesized-receiver methods, params[0] is the implicit `this` receiver.
    if (synthesize_this_param) {
        IRType* this_param_type = ir_function_parameters.empty() ? nullptr
                                                                   : ir_function_parameters[0];
        IRValue* this_param = ir_value_create_register(this_param_type, "this");
        ir_function_add_param(ir_func, this_param);
    }
    for (size_t i = 0; i < func->param_count; i++) {
        // Create null-terminated copy of parameter name
        size_t const param_name_len = func->params[i].name_length;
        char* param_name_buf = static_cast<char*>(vj_heap_alloc(param_name_len + 1));
        if (!param_name_buf) {
            continue;
        }
        memcpy(param_name_buf, func->params[i].name, param_name_len);
        param_name_buf[param_name_len] = '\0';

        size_t const parameter_index = (synthesize_this_param ? 1 : 0) + i;
        IRType* param_type = parameter_index < ir_function_parameters.size()
                                 ? ir_function_parameters[parameter_index]
                                 : nullptr;
        IRValue* param_val = ir_value_create_register(param_type, param_name_buf);
        ir_function_add_param(ir_func, param_val);
        vj_heap_free(param_name_buf);
    }
    ir_func->default_value_count = ir_func->param_count;
    if (ir_func->default_value_count > 0) {
        ir_func->default_values = static_cast<IRDefaultValue*>(
            vj_heap_calloc(ir_func->default_value_count, sizeof(IRDefaultValue)));
        if (ir_func->default_values) {
            size_t const default_offset = synthesize_this_param ? 1 : 0;
            for (size_t i = 0; i < func->param_count; i++) {
                ASTExpr const* expression = func->params[i].default_expr;
                IRDefaultValue* value = &ir_func->default_values[default_offset + i];
                if (!expression) continue;
                value->source_line = static_cast<uint32_t>(expression->location.line);
                value->source_column = static_cast<uint32_t>(expression->location.column);
                value->source_offset = static_cast<uint32_t>(expression->location.offset);
                switch (expression->type) {
                    case EXPR_NULL: value->kind = IR_DEFAULT_NULL; break;
                    case EXPR_BOOL:
                        value->kind = IR_DEFAULT_BOOL;
                        value->integer = expression->as.bool_lit.value ? 1 : 0;
                        break;
                    case EXPR_INTEGER:
                        value->kind = IR_DEFAULT_INT;
                        value->integer = expression->as.integer_lit.value;
                        break;
                    case EXPR_FLOAT:
                        value->kind = IR_DEFAULT_FLOAT;
                        value->floating = expression->as.float_lit.value;
                        break;
                    case EXPR_STRING:
                        value->kind = IR_DEFAULT_STRING;
                        value->string = static_cast<char*>(
                            vj_heap_alloc(expression->as.string_lit.length + 1));
                        if (value->string) {
                            memcpy(value->string, expression->as.string_lit.value,
                                   expression->as.string_lit.length);
                            value->string[expression->as.string_lit.length] = '\0';
                        }
                        break;
                    default:
                        value->kind = IR_DEFAULT_UNSUPPORTED;
                        break;
                }
            }
        }
    }

    if (builder->emit_external_only ||
        (builder->use_prebuilt_stdlib_link && builder->current_source_module_path &&
         ir_import_path_is_prebuilt_bundle(builder->current_source_module_path))) {
        function_profile_scope.setKind("declaration");
        ir_func->is_external = true;
        symbols->current_scope = saved_scope;
        builder->symbol_map.resize(saved_symbol_count);
        while (builder->local_vars.size() > saved_local_count) {
            vj_heap_free(builder->local_vars.back().name);
            builder->local_vars.pop_back();
        }
        builder->scope_stack_top = saved_scope_stack_top;
        builder->current_function = saved_current_function;
        builder->current_ast_function = saved_current_ast_function;
        builder->current_block = saved_current_block;
        return ir_func;
    }

    // Async source functions are lowered into a public Promise wrapper plus a
    // private suspendable `$asyncBody`.  Both sides are part of the callable's
    // execution contract: the wrapper must be able to create the Promise and
    // the body must retain its continuation graph.  Do not discard their IR
    // here and expect the bytecode emitter to recover it later; a lazy emitter
    // can defer an existing body, but it cannot emit a body that was never
    // built.
    const bool async_execution_body =
        func->is_async || func->is_async_wrapper ||
        (func->was_async && !func->is_async_wrapper);
    const bool profile_selected_eager =
        builder->eager_function_names.contains(ir_func_name) ||
        builder->eager_function_names.contains(raw_func_name_buf);
    if (builder->lazy_function_bodies && func_decl != builder->lazy_materializing_declaration &&
        !async_execution_body &&
        !(func->name_length == 4 && memcmp(func->name, "main", 4) == 0) &&
        !(func->name_length == 8 && memcmp(func->name, "__vj_init", 8) == 0) &&
        !profile_selected_eager) {
        // V8's lazy boundary retains the callable metadata but does not build
        // an execution graph or frame layout until the function is requested.
        // Keep this IR function declaration intentionally body-less; the
        // materialization transaction below re-enters this routine with lazy
        // emission disabled and constructs the complete body in the same slot.
        ir_func->has_lazy_body = true;
        function_profile_scope.setKind("deferred");
        IRBuilder::LazyFunctionOwner owner;
        owner.declaration = func_decl;
        owner.symbols = symbols;
        if (builder->current_source_module_path)
            owner.module_path = builder->current_source_module_path;
        if (func->name) owner.declared_name.assign(func->name, func->name_length);
        if (builder->current_struct_name) owner.struct_name = builder->current_struct_name;
        builder->lazy_function_owners.emplace(ir_func, std::move(owner));
        ir_builder_restore_function_bindings(builder, saved_symbol_count, saved_local_count,
                                             saved_scope_stack_top);
        symbols->current_scope = saved_scope;
        builder->current_function = saved_current_function;
        builder->current_ast_function = saved_current_ast_function;
        builder->current_block = saved_current_block;
        return ir_func;
    }

    builder->current_function = ir_func;
    builder->current_ast_function = func;

    // NOTE: func_scope was already entered earlier in this function for param type lookup

    // Create entry block
    IRBasicBlock* entry = ir_builder_create_block(builder, "entry");
    ir_builder_set_insert_point(builder, entry);

    // For synthesized-receiver methods, allocate and initialize the implicit `this`
    // parameter first.
    size_t param_offset = 0;
    if (synthesize_this_param) {
        IRType* this_type = ir_function_parameters.empty() ? nullptr : ir_function_parameters[0];
        IRValue* this_alloca = build_alloca(builder, this_type, "this");
        IRValue* this_param = ir_func->params[0];  // The implicit `this` parameter
        build_store(builder, this_param, this_alloca);
        ir_builder_set_local_var(builder, "this", this_alloca);
        param_offset = 1;
    }

    // Allocate and initialize explicit parameters
    for (size_t i = 0; i < func->param_count; i++) {
        // Create null-terminated copy of parameter name
        size_t param_name_len = func->params[i].name_length;
        char param_name_buf[256];
        if (param_name_len >= sizeof(param_name_buf)) {
            param_name_len = sizeof(param_name_buf) - 1;
        }
        memcpy(param_name_buf, func->params[i].name, param_name_len);
        param_name_buf[param_name_len] = '\0';

        size_t const parameter_index = param_offset + i;
        IRType* param_type = parameter_index < ir_function_parameters.size()
                                 ? ir_function_parameters[parameter_index]
                                 : nullptr;

        // Allocate stack space for parameter
        IRValue* alloca = build_alloca(builder, param_type, param_name_buf);

        // Get parameter value (already created above, offset by `this` if method)
        IRValue* param_val = ir_func->params[param_offset + i];

        // Store parameter to stack slot
        build_store(builder, param_val, alloca);

        // Map symbol to alloca
        const Symbol* param_sym = func->params[i].checked_binding;
        if (!param_sym) param_sym = symbol_table_lookup(symbols, param_name_buf);
        if (param_sym) {
            ir_builder_set_symbol_value(builder, param_sym, alloca);
        }
        ir_builder_set_local_var(builder, param_name_buf, alloca);

        if (is_method && !synthesize_this_param && i == 0 &&
            strcmp(param_name_buf, "self") == 0) {
            ir_builder_set_local_var(builder, "this", alloca);
        }
    }

    // Translate function body
    if (func->body) {
        IRFunctionProfileScope translation_profile(
            builder->root_source_module_path, func_name_buf);
        translation_profile.setKind("body-translation");
        if (!ir_builder_translate_stmt(builder, func->body, symbols)) {
            if (!builder->error_message) {
                ir_builder_set_error(builder, "Failed to translate function body: %s",
                                     func_name_buf);
            }
            // Roll back partially created function so future attempts can retry,
            // even if nested on-demand compilation appended sibling functions after it.
            ir_builder_unlink_function(builder, ir_func);
            builder->current_function = saved_current_function;
            builder->current_ast_function = saved_current_ast_function;
            builder->current_block = saved_current_block;
            ir_builder_restore_function_bindings(builder, saved_symbol_count, saved_local_count,
                                                 saved_scope_stack_top);
            symbols->current_scope = saved_scope;
            return nullptr;
        }
    }

    // Add terminator if missing
    if (!ir_builder_block_has_terminator(builder)) {
        // Execute deferred statements before implicit return (LIFO)
        for (size_t i = builder->defer_stack.size(); i-- > 0;) {
            if (!ir_builder_translate_stmt(builder, builder->defer_stack[i].stmt, symbols)) {
                ir_builder_unlink_function(builder, ir_func);
                builder->current_function = saved_current_function;
                builder->current_ast_function = saved_current_ast_function;
                builder->current_block = saved_current_block;
                ir_builder_restore_function_bindings(builder, saved_symbol_count, saved_local_count,
                                                     saved_scope_stack_top);
                symbols->current_scope = saved_scope;
                return nullptr;
            }
        }

        auto const return_type_view = vj::IRTypeView{return_type};
        if (return_type_view.kind() == vj::IRTypeKindEnum::Void) {
            build_return_void(builder);
        } else {
            // Return zero/default value
            IRValue* zero = ir_value_create_const_int(
                0, static_cast<IRTypeKind>(return_type_view.kind()));
            build_return(builder, zero);
        }
    }

    bool borrowed_pointers_valid = false;
    {
        IRFunctionProfileScope borrow_profile(
            builder->root_source_module_path, func_name_buf);
        borrow_profile.setKind("borrow-validation");
        borrowed_pointers_valid = ir_builder_validate_borrowed_pointer_escapes(builder, ir_func);
    }
    if (!borrowed_pointers_valid) {
        ir_builder_unlink_function(builder, ir_func);
        builder->current_function = saved_current_function;
        builder->current_ast_function = saved_current_ast_function;
        builder->current_block = saved_current_block;
        ir_builder_restore_function_bindings(builder, saved_symbol_count, saved_local_count,
                                             saved_scope_stack_top);
        symbols->current_scope = saved_scope;
        return nullptr;
    }

    // Clear defer stack for next function
    builder->defer_stack.clear();

    ir_builder_restore_function_bindings(builder, saved_symbol_count, saved_local_count,
                                         saved_scope_stack_top);

    // Restore original scope
    symbols->current_scope = saved_scope;

    builder->current_function = saved_current_function;
    builder->current_ast_function = saved_current_ast_function;
    builder->current_block = saved_current_block;
    function_profile_scope.setKind("body");
    return ir_func;
}

// ============================================================================
// Statement Translation
// ============================================================================

bool ir_builder_translate_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    if (!builder || !stmt) {
        return false;
    }
    IRNodeProfileScope node_profile(ir_function_profile_state.statements[static_cast<unsigned char>(stmt->type)]);

    const char* debug_file =
        (builder->module && builder->module->name) ? builder->module->name : nullptr;
    ir_set_current_debug_loc(debug_file, (uint32_t)stmt->location.line,
                             (uint32_t)stmt->location.column);

    switch (stmt->type) {
        case STMT_EXPRESSION:
            return translate_expr_stmt(builder, stmt, symbols);
        case STMT_BLOCK:
            return translate_block_stmt(builder, stmt, symbols);
        case STMT_IF:
            return translate_if_stmt(builder, stmt, symbols);
        case STMT_WHILE:
            return translate_while_stmt(builder, stmt, symbols);
        case STMT_FOR:
            return translate_for_stmt(builder, stmt, symbols);
        case STMT_FOR_IN:
            return translate_for_in_stmt(builder, stmt, symbols);
        case STMT_RETURN:
            return translate_return_stmt(builder, stmt, symbols);
        case STMT_BREAK:
            return translate_break_stmt(builder, symbols);
        case STMT_CONTINUE:
            return translate_continue_stmt(builder, symbols);
        case STMT_TRY:
            return translate_try_stmt(builder, stmt, symbols);
        case STMT_THROW:
            return translate_throw_stmt(builder, stmt, symbols);
        case STMT_DEFER:
            return translate_defer_stmt(builder, stmt, symbols);
        case STMT_EMPTY:
            return true;  // Nothing to do
        case STMT_DECL:
            return translate_decl_stmt(builder, stmt, symbols);
        case STMT_COMPTIME:
            ir_builder_set_error(
                builder, "Unmaterialized comptime statement reached runtime IR generation");
            return false;
        default:
            ir_builder_set_error(builder, "Unsupported statement type");
            return false;
    }
}

static bool translate_block_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTBlockStmt const* block = &stmt->as.block;

    // Enter an explicit block scope for IR translation.
    // Do not guess scopes from child ordering.
    bool entered_scope = false;

    if (symbols && symbols->current_scope) {
        entered_scope = (symbol_table_enter_scope(symbols, SCOPE_BLOCK, nullptr) != nullptr);
    }

    // Push an IR-level scope watermark so any local_vars/symbol_map entries
    // added inside this block are automatically cleaned up on exit.
    ir_builder_push_scope(builder);

    // Increment block depth for defer scoping
    builder->block_depth++;
    size_t const current_depth = builder->block_depth;
    size_t const defer_base_count = builder->defer_stack.size();

    for (size_t i = 0; i < block->count; i++) {
        if (!ir_builder_translate_stmt(builder, block->statements[i], symbols)) {
            builder->block_depth--;
            ir_builder_pop_scope(builder);
            if (entered_scope) {
                symbol_table_exit_scope(symbols);
            }
            return false;
        }

        // Stop if block terminated
        if (ir_builder_block_has_terminator(builder)) {
            break;
        }
    }

    // Control-transfer statements already emitted their path-local defers
    // before the terminator. Only the normal fallthrough path needs the
    // block-exit cleanup and watermark restoration; restoring the watermark
    // after a throw/return would re-register a defer that already executed.
    if (!ir_builder_block_has_terminator(builder)) {
        if (!execute_and_pop_block_defers(builder, current_depth, symbols)) {
            builder->defer_stack.resize(defer_base_count);
            builder->block_depth--;
            ir_builder_pop_scope(builder);
            if (entered_scope) {
                symbol_table_exit_scope(symbols);
            }
            return false;
        }
        builder->defer_stack.resize(defer_base_count);
    }

    // Decrement block depth
    builder->block_depth--;

    ir_builder_pop_scope(builder);
    // Restore scope
    if (entered_scope) {
        symbol_table_exit_scope(symbols);
    }

    return true;
}

enum class IRPatternBindingMode : uint8_t {
    Declare,
    Assign,
    Match,
};

inline constexpr auto IR_PATTERN_DECLARE = IRPatternBindingMode::Declare;
inline constexpr auto IR_PATTERN_ASSIGN = IRPatternBindingMode::Assign;
inline constexpr auto IR_PATTERN_MATCH = IRPatternBindingMode::Match;

static IRType* ir_builder_enum_payload_type(IRBuilder* builder,
                                            const ASTEnumVariant* variant,
                                            const ASTEnumDecl* enum_decl,
                                            const Type* applied_owner_type);
static Type* ir_builder_enum_payload_semantic_type(IRBuilder* builder,
                                                   const ASTEnumDecl* enum_decl,
                                                   const ASTTypeExpr* type_expr,
                                                   const Type* applied_owner_type);
static const Symbol* ir_builder_lookup_pattern_variant(SymbolTable* symbols,
                                                 const ASTPattern* pattern);

static bool ir_builder_interface_return_uses_generic_parameter(
    const ASTTypeExpr* type_expr, const ASTInterfaceDecl* interface_decl) {
    if (!type_expr || !interface_decl) return false;

    switch (type_expr->kind) {
        case AST_TYPE_GENERIC_PARAM:
            return true;
        case AST_TYPE_NAMED:
            for (size_t i = 0; i < interface_decl->type_param_count; ++i) {
                const ASTTypeParam* param = &interface_decl->type_params[i];
                if (param->name && type_expr->as.named.name &&
                    param->name_length == type_expr->as.named.length &&
                    strncmp(param->name, type_expr->as.named.name,
                            type_expr->as.named.length) == 0) {
                    return true;
                }
            }
            return false;
        case AST_TYPE_APPLIED:
            if (ir_builder_interface_return_uses_generic_parameter(
                    type_expr->as.applied.base, interface_decl)) {
                return true;
            }
            for (size_t i = 0; i < type_expr->as.applied.arg_count; ++i) {
                if (ir_builder_interface_return_uses_generic_parameter(
                        type_expr->as.applied.type_args[i], interface_decl)) {
                    return true;
                }
            }
            return false;
        case AST_TYPE_ARRAY:
            return ir_builder_interface_return_uses_generic_parameter(
                type_expr->as.array.element_type, interface_decl);
        case AST_TYPE_FUNCTION:
            for (size_t i = 0; i < type_expr->as.function.param_count; ++i) {
                if (ir_builder_interface_return_uses_generic_parameter(
                        type_expr->as.function.param_types[i], interface_decl)) {
                    return true;
                }
            }
            return ir_builder_interface_return_uses_generic_parameter(
                type_expr->as.function.return_type, interface_decl);
        case AST_TYPE_NULLABLE:
            return ir_builder_interface_return_uses_generic_parameter(
                type_expr->as.nullable.inner, interface_decl);
        case AST_TYPE_UNION:
            for (size_t i = 0; i < type_expr->as.union_type.member_count; ++i) {
                if (ir_builder_interface_return_uses_generic_parameter(
                        type_expr->as.union_type.members[i], interface_decl)) {
                    return true;
                }
            }
            return false;
        case AST_TYPE_POINTER:
        case AST_TYPE_REFERENCE:
            return ir_builder_interface_return_uses_generic_parameter(
                type_expr->as.pointer.pointee, interface_decl);
        default:
            return false;
    }
}

static bool ir_builder_interface_method_uses_generic_return(const Type* interface_type,
                                                             size_t method_index) {
    if (!interface_type || vj::TypeView(interface_type).kind() !=
                               vj::TypeKindEnum::Interface) {
        return false;
    }
    const ASTInterfaceDecl* interface_decl =
        vj::TypeView(interface_type).interface_declaration();
    if (!interface_decl) return false;
    if (method_index >= interface_decl->method_count) return false;
    return ir_builder_interface_return_uses_generic_parameter(
        interface_decl->methods[method_index].return_type, interface_decl);
}

static bool translate_binding_pattern(IRBuilder* builder, const ASTPattern* pattern,
                                      IRValue* value, SymbolTable* symbols,
                                      IRPatternBindingMode mode, bool is_mutable) {
    if (!builder || !pattern || !value || !symbols) {
        return false;
    }

    switch (pattern->kind) {
        case PATTERN_WILDCARD:
            return true;

        case PATTERN_IDENTIFIER: {
            const size_t source_len = pattern->as.identifier.name_length;
            if (!pattern->as.identifier.name || source_len == 0) {
                return false;
            }
            char name[256];
            const size_t name_len =
                source_len < sizeof(name) - 1 ? source_len : sizeof(name) - 1;
            memcpy(name, pattern->as.identifier.name, name_len);
            name[name_len] = '\0';

            const Symbol* symbol = mode == IR_PATTERN_DECLARE
                                 ? symbol_table_lookup_local(symbols, name)
                                 : symbol_table_lookup(symbols, name);
            if (!symbol && mode != IR_PATTERN_ASSIGN) {
                SourceLocation const loc = {};
                uint32_t const flags =
                    (is_mutable || pattern->as.identifier.is_mutable) ? SYMBOL_FLAG_MUTABLE : 0;
                symbol = symbol_table_define(symbols, name, SYMBOL_VARIABLE, flags, loc);
            }
            IRValue* slot = nullptr;
            if (mode == IR_PATTERN_MATCH) {
                // A pattern introduces an arm-local binding. Reuse slots only
                // within this arm (including OR alternatives), never an outer
                // binding that happens to have the same spelling or symbol.
                if (builder->scope_stack_top == 0) {
                    ir_builder_set_error(builder, "Match binding requires an owning IR scope");
                    return false;
                }
                const auto& scope = builder->scope_stack[builder->scope_stack_top - 1];
                if (symbol) {
                    for (size_t i = builder->symbol_map.size(); i-- > scope.sym_watermark;) {
                        if (builder->symbol_map[i].symbol == symbol) {
                            slot = builder->symbol_map[i].value;
                            break;
                        }
                    }
                }
                if (!slot) {
                    for (size_t i = builder->local_vars.size(); i-- > scope.local_watermark;) {
                        if (strcmp(builder->local_vars[i].name, name) == 0) {
                            slot = builder->local_vars[i].value;
                            break;
                        }
                    }
                }
            } else {
                slot = symbol ? ir_builder_get_symbol_value(builder, symbol) : nullptr;
                if (!slot) slot = ir_builder_get_local_var(builder, name);
            }
            if (!slot && mode != IR_PATTERN_ASSIGN) {
                slot = build_alloca(builder, value->type, name);
                if (symbol) {
                    ir_builder_set_symbol_value(builder, symbol, slot);
                }
                ir_builder_set_local_var(builder, name, slot);
            }
            if (!slot) {
                ir_builder_set_error(builder, "Pattern binding is not available in IR: %s", name);
                return false;
            }
            build_store(builder, value, slot);
            return true;
        }

        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (value->type && value->type->kind==IR_TYPE_STRUCT) {
                if (pattern->as.array.rest || pattern->as.array.element_count!=value->type->struct_type.field_count) {
                    ir_builder_set_error(builder,"Checked enum tuple binding requires its exact arity"); return false;
                }
                for(size_t i=0;i<pattern->as.array.element_count;++i) {
                    auto* field_type=value->type->struct_type.field_types[i];
                    auto* get=ir_inst_create(IR_STRUCT_GET,field_type); if(!get) return false;
                    ir_block_append_inst(builder->current_block,get);
                    auto* field=ir_builder_create_temp(builder,field_type); if(!field) return false;
                    get->result=field; field->reg.def=get;
                    ir_inst_add_operand(get,value); ir_inst_add_operand(get,ir_value_create_const_int(i,IR_TYPE_I64));
                    if(!translate_binding_pattern(builder,pattern->as.array.elements[i],field,symbols,mode,is_mutable)) return false;
                }
                return true;
            }
#endif
            IRType* element_type = ir_type_create_primitive(IR_TYPE_I64);
            auto const value_type_view = vj::IRTypeView{value->type};
            auto const array_element_view = value_type_view.array_element_type();
            bool const dynamic_array = value_type_view.kind() == vj::IRTypeKindEnum::Any ||
                                       (value_type_view.is_array() && array_element_view &&
                                        array_element_view.kind() == vj::IRTypeKindEnum::Any);
            if (value_type_view.is_array() && array_element_view) {
                element_type = const_cast<IRType*>(array_element_view.raw());
            }

            IRValue* get_fn = nullptr;
            IRValue* slice_fn = nullptr;
            if (dynamic_array) {
                const Symbol* get_sym = symbol_table_lookup(symbols, "_json_array_get_value");
                const Symbol* slice_sym = symbol_table_lookup(symbols, "_json_array_slice_value");
                if (!get_sym || get_sym->kind != SYMBOL_FUNCTION || !slice_sym ||
                    slice_sym->kind != SYMBOL_FUNCTION) {
                    ir_builder_set_error(builder, "JSON dynamic array pattern runtime contract is unavailable");
                    return false;
                }
                get_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, get_sym, nullptr, "_json_array_get_value");
                slice_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, slice_sym, nullptr, "_json_array_slice_value");
                if (!get_fn || !slice_fn) {
                    return false;
                }
            }
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                IRValue* element = nullptr;
                IRValue* index = ir_value_create_const_int((int64_t)i, IR_TYPE_I64);
                if (dynamic_array) {
                    IRValue* args[2] = {value, index};
                    element = build_call(builder, get_fn, args, 2, false);
                } else {
                    IRInstruction* get = ir_inst_create(IR_ARRAY_GET, element_type);
                    element = ir_builder_create_temp(builder, element_type);
                    get->result = element;
                    element->reg.def = get;
                    ir_inst_add_operand(get, value);
                    ir_inst_add_operand(get, index);
                    ir_block_append_inst(builder->current_block, get);
                }
                if (!element) {
                    return false;
                }
                if (!translate_binding_pattern(builder, pattern->as.array.elements[i], element,
                                               symbols, mode, is_mutable)) {
                    return false;
                }
            }
            if (pattern->as.array.rest) {
                IRValue* rest_value = nullptr;
                if (dynamic_array) {
                    const Symbol* len_sym = symbol_table_lookup(symbols, "_json_array_length_value");
                    if (!len_sym || len_sym->kind != SYMBOL_FUNCTION) {
                        ir_builder_set_error(builder, "JSON dynamic array length runtime contract is unavailable");
                        return false;
                    }
                    IRValue* len_fn = ir_builder_make_function_ref_from_symbol(
                        builder, symbols, len_sym, nullptr, "_json_array_length_value");
                    if (!len_fn) {
                        return false;
                    }
                    IRValue* len_args[1] = {value};
                    IRValue* end = build_call(builder, len_fn, len_args, 1, false);
                    if (!end) {
                        return false;
                    }
                    IRValue* slice_args[3] = {
                        value,
                        ir_value_create_const_int(
                            (int64_t)pattern->as.array.element_count, IR_TYPE_I64),
                        end};
                    rest_value = build_call(builder, slice_fn, slice_args, 3, false);
                } else {
                    IRType* slice_type = ir_type_create_array(element_type, 0);
                    IRInstruction* len =
                        ir_inst_create(IR_ARRAY_LEN, ir_type_create_primitive(IR_TYPE_I64));
                    IRValue* end =
                        ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I64));
                    len->result = end;
                    end->reg.def = len;
                    ir_inst_add_operand(len, value);
                    ir_block_append_inst(builder->current_block, len);
                    IRInstruction* slice = ir_inst_create(IR_ARRAY_SLICE, slice_type);
                    rest_value = ir_builder_create_temp(builder, slice_type);
                    slice->result = rest_value;
                    rest_value->reg.def = slice;
                    ir_inst_add_operand(slice, value);
                    ir_inst_add_operand(
                        slice, ir_value_create_const_int(
                                   (int64_t)pattern->as.array.element_count, IR_TYPE_I64));
                    ir_inst_add_operand(slice, end);
                    ir_block_append_inst(builder->current_block, slice);
                }
                if (!rest_value) {
                    return false;
                }
                if (!translate_binding_pattern(builder, pattern->as.array.rest, rest_value,
                                               symbols, mode, is_mutable)) {
                    return false;
                }
            }
            return true;
        }

        case PATTERN_STRUCT: {
            auto const value_type_view = vj::IRTypeView{value->type};
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                size_t field_index = 0;
                IRType* field_type = nullptr;
                bool found = false;
                IRValue* field_value = nullptr;
                const bool dynamic_object =
                    value_type_view.kind() == vj::IRTypeKindEnum::Any;
                if (dynamic_object) {
                    const Symbol* getter = symbol_table_lookup(symbols, "_json_object_get_value");
                    if (!getter || getter->kind != SYMBOL_FUNCTION) {
                        ir_builder_set_error(builder,
                                             "JSON object pattern runtime contract is unavailable");
                        return false;
                    }
                    IRValue* getter_fn = ir_builder_make_function_ref_from_symbol(
                        builder, symbols, getter, nullptr, "_json_object_get_value");
                    if (!getter_fn) {
                        ir_builder_set_error(builder,
                                             "Unable to resolve JSON object pattern runtime");
                        return false;
                    }
                    IRValue* key = ir_builder_get_or_create_string(
                        builder, field->name, field->name_length);
                    IRValue* args[2] = {value, key};
                    field_value = build_call(builder, getter_fn, args, 2, false);
                    if (!field_value) {
                        return false;
                    }
                    found = true;
                } else if (value_type_view.is_struct()) {
                    auto const field_names = value_type_view.struct_field_names();
                    auto const field_types = value_type_view.struct_fields();
                    for (size_t j = 0; j < field_names.size() && j < field_types.size(); j++) {
                        const char* field_name = field_names[j];
                        if (field_name && strlen(field_name) == field->name_length &&
                            strncmp(field_name, field->name, field->name_length) == 0) {
                            field_index = j;
                            field_type = field_types[j];
                            found = true;
                            break;
                        }
                    }
                    if (found) {
                        IRInstruction* get = ir_inst_create(IR_STRUCT_GET, field_type);
                        field_value = ir_builder_create_temp(builder, field_type);
                        get->result = field_value;
                        field_value->reg.def = get;
                        ir_inst_add_operand(get, value);
                        ir_inst_add_operand(get,
                                            ir_value_create_const_int((int64_t)field_index,
                                                                      IR_TYPE_I64));
                        ir_block_append_inst(builder->current_block, get);
                    }
                }
                if (!found) {
                    ir_builder_set_error(builder, "Struct pattern field is not available in IR: %.*s",
                                         (int)field->name_length, field->name);
                    return false;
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
                if (!translate_binding_pattern(builder, child, field_value, symbols, mode,
                                               is_mutable)) {
                    return false;
                }
            }
            if (pattern->as.struct_pattern.rest) {
                if (pattern->as.struct_pattern.rest->kind != PATTERN_WILDCARD) {
                    ir_builder_set_error(builder,
                                         "Struct rest patterns do not introduce bindings");
                    return false;
                }
            }
            return true;
        }

        case PATTERN_GUARD:
            return translate_binding_pattern(builder, pattern->as.guard.pattern, value, symbols,
                                             mode, is_mutable);
        case PATTERN_OR:
            return mode == IR_PATTERN_MATCH;
        case PATTERN_VARIANT: {
            if (mode != IR_PATTERN_MATCH) {
                return false;
            }
            if (!pattern->as.variant.inner) {
                return true;
            }
            Symbol const* variant_symbol = ir_builder_lookup_pattern_variant(symbols, pattern);
            IRType* payload_type =
                variant_symbol && variant_symbol->enum_variant
                    ? ir_builder_enum_payload_type(builder, variant_symbol->enum_variant,
                                                   variant_symbol->enum_decl, nullptr)
                    : ir_type_create_primitive(IR_TYPE_ANY);
            IRInstruction* get = ir_inst_create(IR_VARIANT_GET_PAYLOAD, payload_type);
            IRValue* payload = ir_builder_create_temp(builder, payload_type);
            get->result = payload;
            payload->reg.def = get;
            ir_inst_add_operand(get, value);
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (!variant_symbol) {
                ir_builder_set_error(builder, "Checked enum extraction requires a variant declaration");
                return false;
            }
            ir_inst_add_operand(get, ir_value_create_const_int(
                static_cast<int64_t>(variant_symbol->enum_discriminant), IR_TYPE_I64));
#endif
            ir_block_append_inst(builder->current_block, get);
            return translate_binding_pattern(builder, pattern->as.variant.inner, payload, symbols,
                                             mode, is_mutable);
        }
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            return mode == IR_PATTERN_MATCH;
    }
    return false;
}

static bool translate_destruct_decl_pattern(IRBuilder* builder, const ASTPattern* pattern,
                                            IRValue* value, SymbolTable* symbols,
                                            bool is_mutable) {
    return translate_binding_pattern(builder, pattern, value, symbols, IR_PATTERN_DECLARE,
                                     is_mutable);
}

static bool translate_decl_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    // NOLINTNEXTLINE(misc-const-correctness): declaration metadata is stored in Symbol::data.
    ASTDecl* decl = stmt->as.decl_stmt.decl;
    if (!decl) {
        return true;
    }

    if (decl->type == DECL_VARIABLE) {
        ASTVarDecl const* var = &decl->as.var;

        // Create null-terminated copy of the variable name
        char name_buf[256];
        size_t const len =
            var->name_length < sizeof(name_buf) - 1 ? var->name_length : sizeof(name_buf) - 1;
        memcpy(name_buf, var->name, len);
        name_buf[len] = '\0';

        // Resolve declaration symbol in CURRENT scope only.
        // Never reuse parent/global symbols for local declarations.
        Symbol* sym = var->checked_binding;
        if (!sym) sym = symbol_table_lookup_local(symbols, name_buf);
        if (!sym) {
            // Symbol not found in current scope - define local variable now.
            SourceLocation const loc = {};
            uint32_t const flags = var->is_mutable ? SYMBOL_FLAG_MUTABLE : 0;
            sym = symbol_table_define(symbols, name_buf, SYMBOL_VARIABLE, flags, loc);
            if (!sym) {
                ir_builder_set_error(builder, "Failed to define local variable: %s", name_buf);
                return false;
            }
        }

        // A variable declaration cannot bind to a non-variable symbol in the same scope.
        if (sym->kind != SYMBOL_VARIABLE && sym->kind != SYMBOL_PARAMETER) {
            ir_builder_set_error(
                builder, "Cannot declare variable '%s': conflicting symbol kind in current scope",
                name_buf);
            return false;
        }

        // Preserve the originating declaration so later identifier/type recovery
        // can inspect the initializer when semantic symbol typing is incomplete.
        sym->declaration = decl;

        Type* declared_type = nullptr;
        if (var->type_expr && var->type_expr->kind == AST_TYPE_NAMED) {
            declared_type = ir_builder_resolve_semantic_type_name(
                builder, symbols, var->type_expr->as.named.name,
                var->type_expr->as.named.length);
        } else if (var->type_expr && var->type_expr->kind == AST_TYPE_APPLIED &&
                   var->type_expr->as.applied.base &&
                   var->type_expr->as.applied.base->kind == AST_TYPE_NAMED) {
            declared_type = ir_builder_resolve_semantic_type_name(
                builder, symbols, var->type_expr->as.applied.base->as.named.name,
                var->type_expr->as.applied.base->as.named.length);
        } else if (var->type_name && var->type_name_length > 0) {
            declared_type = ir_builder_resolve_semantic_type_name(
                builder, symbols, var->type_name, var->type_name_length);
        } else if (sym->type) {
            declared_type = sym->type;
        }
        declared_type = declared_type ? type_resolve(declared_type) : nullptr;

        // Determine variable type from symbol, initializer, or default
        IRType* var_type = nullptr;
        bool symbol_type_is_placeholder = false;
        if (declared_type && !type_is_placeholder_for_inference(declared_type)) {
            var_type = ir_builder_ast_type_to_ir(builder, declared_type);
        } else if (sym->type && !type_is_placeholder_for_inference(sym->type)) {
            var_type = ir_builder_ast_type_to_ir(builder, sym->type);
        } else if (var->type_expr) {
            var_type = ir_builder_resolve_type_expr(builder, var->type_expr);
        } else if (var->type_name && var->type_name_length > 0) {
            var_type = ir_builder_resolve_type_name(builder, var->type_name,
                                                    var->type_name_length);
        } else if (sym->type) {
            symbol_type_is_placeholder = type_is_placeholder_for_inference(sym->type);
            var_type = ir_builder_ast_type_to_ir(builder, sym->type);
        }
        if (var->initializer && symbol_type_is_placeholder) {
            Type* init_sem_type = ir_builder_get_semantic_expr_type(builder, var->initializer, symbols);
            if (init_sem_type && !type_is_placeholder_for_inference(init_sem_type)) {
                sym->type = init_sem_type;
                var_type = ir_builder_ast_type_to_ir(builder, init_sem_type);
            }
        }
        if (var->initializer && var->initializer->type == EXPR_LAMBDA &&
            (!var_type || !vj::IRTypeView{var_type}.is_function())) {
            IRType* lambda_type = ir_builder_get_expr_type(builder, var->initializer, symbols);
            if (lambda_type && vj::IRTypeView{lambda_type}.is_function()) {
                var_type = lambda_type;
            }
        }
        if ((!var_type || ir_type_is_placeholder_for_inference(var_type)) && var->initializer) {
            // Infer type from initializer expression (important for imported
            // function locals where semantic analysis didn't set the type)
            var_type = ir_builder_get_expr_type(builder, var->initializer, symbols);
        }
        if (var->initializer) {
            // Keep the most precise aggregate shape we can recover from the
            // initializer. Imported struct-return values can lose metadata
            // through symbol typing, but the initializer still knows the exact
            // field layout we need for later member access.
            IRType* init_type = ir_builder_get_expr_type(builder, var->initializer, symbols);
            auto const init_type_view = vj::IRTypeView{init_type};
            auto const var_type_view = vj::IRTypeView{var_type};
            bool const var_is_pointer =
                var_type_view && var_type_view.kind() == vj::IRTypeKindEnum::Ptr;
            bool const var_is_struct = var_type_view.is_struct();
            if (init_type_view.is_struct() &&
                ir_type_has_struct_field_metadata(init_type) &&
                (!var_type || (!var_is_pointer && !var_is_struct) ||
                 (var_is_struct && !ir_type_has_struct_field_metadata(var_type)))) {
                var_type = init_type;
            }
        }
        if (!var_type) {
            // Default to i64 for untyped variables
            var_type = ir_type_create_primitive(IR_TYPE_I64);
        }
        if (declared_type &&
            vj::TypeView(type_resolve(declared_type)).kind() == vj::TypeKindEnum::Union) {
            // A union alias always uses the tagged dynamic ABI. Do not let an
            // interface-shaped initializer replace that declared representation
            // with a raw pointer during local type recovery.
            var_type = ir_builder_ast_type_to_ir(builder, declared_type);
        }
        // Allocate space for the variable
        IRValue* var_ptr = build_alloca(builder, var_type, name_buf);
        if (!var_ptr) {
            return false;
        }

        // Register the variable in the IR symbol map
        ir_builder_set_symbol_value(builder, sym, var_ptr);
        ir_builder_set_local_var(builder, name_buf, var_ptr);

        // If there's an initializer, evaluate and store it
        if (var->initializer) {
            IRValue* init_val = ir_builder_translate_expr(builder, var->initializer, symbols);
            if (!init_val) {
                return false;
            }
            init_val = materialize_aggregate_call_result(builder, var->initializer, init_val,
                                                         "init.struct");
            if (!init_val) {
                return false;
            }

            Type* initializer_type =
                ir_builder_get_semantic_expr_type(builder, var->initializer, symbols);
            const bool declared_interface =
                declared_type &&
                vj::TypeView(declared_type).kind() == vj::TypeKindEnum::Interface;
            Type* resolved_initializer_type = initializer_type ? type_resolve(initializer_type) : nullptr;
            if (declared_type && initializer_type &&
                declared_interface && resolved_initializer_type &&
                vj::TypeView(resolved_initializer_type).kind() == vj::TypeKindEnum::Struct &&
                type_compatible(declared_type, resolved_initializer_type)) {
                IRValue* wrapped = ir_builder_wrap_concrete_as_interface(
                    builder, symbols, declared_type, initializer_type, init_val);
                if (!wrapped) return false;
                init_val = wrapped;
            }
            build_store(builder, init_val, var_ptr);
        }

        return true;
    }

    if (decl->type == DECL_DESTRUCTURE) {
        IRValue* initializer =
            ir_builder_translate_expr(builder, decl->as.destruct.initializer, symbols);
        if (!initializer) return false;
        return translate_destruct_decl_pattern(builder, decl->as.destruct.pattern, initializer,
                                               symbols, decl->as.destruct.is_mutable);
    }

    // Other declaration types (functions, etc.) are handled at the top level
    return true;
}

static bool translate_expr_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTExprStmt const* expr_stmt = &stmt->as.expression;
    ASTExpr* expr = expr_stmt->expr;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (expr->type == EXPR_MATCH) {
        (void)translate_match_expr(builder, expr, symbols, true);
        return !builder->has_error;
    }
#endif

    // Calls and checked awaits may successfully produce no value.
    bool may_have_no_result = expr->type == EXPR_CALL;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    may_have_no_result = may_have_no_result ||
        (expr->type == EXPR_UNARY && expr->as.unary.op == ASTTokenKind::KW_AWAIT);
#endif
    if (may_have_no_result) {
        bool const prev_discard = builder->discard_call_result;
        builder->discard_call_result = true;
        (void)ir_builder_translate_expr(builder, expr, symbols);
        builder->discard_call_result = prev_discard;
        // Check if an error was set - NULL is ok for void calls
        return !builder->has_error;
    }

    // For other expressions, NULL is an error
    IRValue const* val = ir_builder_translate_expr(builder, expr, symbols);
    return val != nullptr;
}

static bool translate_if_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTIfStmt const* if_stmt = &stmt->as.if_stmt;

    // Handle if-let binding: if (let x = expr) { ... }
    if (if_stmt->binding_name && if_stmt->binding_name_length > 0 && if_stmt->binding_value) {
        // Evaluate the binding expression
        IRValue* val = ir_builder_translate_expr(builder, if_stmt->binding_value, symbols);
        if (!val) {
            return false;
        }

        // Nullable values use the tagged-any ABI.  A tagged null is a
        // non-zero NaN-box value, so using it directly as a branch condition
        // would incorrectly select the then branch.  Compare against the
        // language null value through the existing any-equality lowering.
        IRValue* cond = val;
#ifdef VJ_CPP_PRODUCT_EXECUTION
        if (val->type && val->type->kind == IR_TYPE_NULLABLE && val->type->nullable_inner &&
            (val->type->nullable_inner->kind == IR_TYPE_I1 || val->type->nullable_inner->kind == IR_TYPE_I64)) {
            IRType* boolean = ir_builder_canonical_primitive_type(builder, IR_TYPE_I1);
            if (!boolean) return false;
            IRInstruction* has = ir_inst_create(IR_OPTIONAL_HAS, boolean);
            if (!has) { ir_builder_set_error(builder, "Cannot allocate optional presence check"); return false; }
            ir_block_append_inst(builder->current_block, has);
            IRValue* presence = ir_value_create_register(boolean, "optional.present");
            if (!presence) { ir_builder_set_error(builder, "Cannot allocate optional presence value"); return false; }
            has->result = presence; presence->reg.def = has;
            ir_inst_add_operand(has, val);
            cond = presence;
        }
#endif
        if (val->type && vj::IRTypeView{val->type}.kind() == vj::IRTypeKindEnum::Any) {
            IRValue* null_value = ir_value_create_const_ptr(nullptr);
            cond = build_cmp(builder, IR_CMP_NE, val, null_value);
            if (!cond) {
                return false;
            }
        }

        // Create basic blocks
        IRBasicBlock* then_block = ir_builder_create_block(builder, "iflet.then");
        IRBasicBlock* else_block =
            if_stmt->else_branch ? ir_builder_create_block(builder, "iflet.else") : nullptr;
        IRBasicBlock* merge_block = ir_builder_create_block(builder, "iflet.end");

        // Branch
        build_branch(builder, cond, then_block, else_block ? else_block : merge_block);

        // Generate then branch with the binding variable in scope
        ir_builder_set_insert_point(builder, then_block);

        // Create the binding variable
        char binding_name_buf[256];
        size_t const bn_len = if_stmt->binding_name_length < sizeof(binding_name_buf) - 1
                                  ? if_stmt->binding_name_length
                                  : sizeof(binding_name_buf) - 1;
        memcpy(binding_name_buf, if_stmt->binding_name, bn_len);
        binding_name_buf[bn_len] = '\0';

        // The semantic if-let scope narrows the binding from T? to T. Keep
        // that concrete type on the IR alloca for primitive values so the
        // native backend can unpack the tagged any result before the binding
        // participates in arithmetic or comparisons.
        const Symbol* binding_sym = symbol_table_lookup_local(symbols, binding_name_buf);
        // Allocate and store the unwrapped value
        IRType* val_type = val->type ? val->type : ir_type_create_primitive(IR_TYPE_I64);
        Type* semantic_binding_type =
            if_stmt->binding_value ? if_stmt->binding_value->inferred_type : nullptr;
        Type narrowed_semantic_type = {};
        if (semantic_binding_type && type_is_nullable(semantic_binding_type)) {
            narrowed_semantic_type = *type_resolve(semantic_binding_type);
            narrowed_semantic_type.flags &= ~TYPE_FLAG_NULLABLE;
            semantic_binding_type = &narrowed_semantic_type;
        }
        if (!semantic_binding_type && binding_sym) {
            semantic_binding_type = binding_sym->type;
        }
        if (semantic_binding_type) {
            IRType* narrowed_type = ir_builder_ast_type_to_ir(builder, semantic_binding_type);
            auto const narrowed_type_view = vj::IRTypeView{narrowed_type};
            auto const narrowed_kind = narrowed_type
                                           ? narrowed_type_view.kind()
                                           : vj::IRTypeKindEnum::Any;
            if (narrowed_type &&
                (narrowed_kind == vj::IRTypeKindEnum::I1 ||
                 narrowed_kind == vj::IRTypeKindEnum::I8 ||
                 narrowed_kind == vj::IRTypeKindEnum::I16 ||
                 narrowed_kind == vj::IRTypeKindEnum::I32 ||
                 narrowed_kind == vj::IRTypeKindEnum::I64 ||
                 narrowed_kind == vj::IRTypeKindEnum::F32 ||
                 narrowed_kind == vj::IRTypeKindEnum::F64 ||
                 narrowed_kind == vj::IRTypeKindEnum::String)) {
                val_type = narrowed_type;
            }
        }
        IRValue* binding_ptr = build_alloca(builder, val_type, binding_name_buf);
#ifdef VJ_CPP_PRODUCT_EXECUTION
        if (val->type && val->type->kind == IR_TYPE_NULLABLE && val->type->nullable_inner &&
            (val->type->nullable_inner->kind == IR_TYPE_I1 || val->type->nullable_inner->kind == IR_TYPE_I64)) {
            IRType* inner = val->type->nullable_inner;
            IRInstruction* unwrap = ir_inst_create(IR_OPTIONAL_UNWRAP, inner);
            if (!unwrap) { ir_builder_set_error(builder, "Cannot allocate optional unwrap"); return false; }
            ir_block_append_inst(builder->current_block, unwrap);
            IRValue* unwrapped = ir_value_create_register(inner, "optional.value");
            if (!unwrapped) { ir_builder_set_error(builder, "Cannot allocate optional unwrap value"); return false; }
            unwrap->result = unwrapped; unwrapped->reg.def = unwrap;
            ir_inst_add_operand(unwrap, val);
            val = unwrapped;
        }
#endif
        build_store(builder, val, binding_ptr);

        // Push an IR scope watermark so the binding variable is strictly scoped
        // to the then-branch.  ir_builder_pop_scope() will remove it on exit.
        ir_builder_push_scope(builder);

        // Register the binding in local_vars and (if semantic analysis created a
        // Symbol for it) in symbol_map, both scoped to this push/pop pair.
        ir_builder_set_local_var(builder, binding_name_buf, binding_ptr);
        if (binding_sym &&
            (binding_sym->kind == SYMBOL_VARIABLE || binding_sym->kind == SYMBOL_PARAMETER)) {
            ir_builder_set_symbol_value(builder, binding_sym, binding_ptr);
        }

        if (!ir_builder_translate_stmt(builder, if_stmt->then_branch, symbols)) {
            ir_builder_pop_scope(builder);
            return false;
        }
        if (!ir_builder_block_has_terminator(builder)) {
            build_jump(builder, merge_block);
        }

        // Pop the binding scope — removes local_var and symbol_map entries that
        // were added inside this push/pop pair, preventing leaks into the else
        // branch or beyond the if-let statement.
        ir_builder_pop_scope(builder);

        // Generate else branch if present
        if (else_block) {
            ir_builder_set_insert_point(builder, else_block);
            if (!ir_builder_translate_stmt(builder, if_stmt->else_branch, symbols)) {
                return false;
            }
            if (!ir_builder_block_has_terminator(builder)) {
                build_jump(builder, merge_block);
            }
        }

        // Continue at merge block
        ir_builder_set_insert_point(builder, merge_block);
        return true;
    }

    // Regular if statement
    // Evaluate condition
    IRValue* cond = ir_builder_translate_expr(builder, if_stmt->condition, symbols);
    if (!cond) {
        return false;
    }

    // Create basic blocks
    IRBasicBlock* then_block = ir_builder_create_block(builder, "if.then");
    IRBasicBlock* else_block =
        if_stmt->else_branch ? ir_builder_create_block(builder, "if.else") : nullptr;
    IRBasicBlock* merge_block = ir_builder_create_block(builder, "if.end");

    // Each CFG branch must see the same active defer stack.  A break,
    // continue, return, or throw in one branch consumes the defers on that
    // path while lowering its cleanup, but must not remove them from sibling
    // paths that still reach the merge block.
    std::vector<IRBuilder::DeferEntry> saved_defer_stack = builder->defer_stack;

    auto restore_defer_stack = [&]() {
        builder->defer_stack = saved_defer_stack;
    };

    auto release_defer_snapshot = [&]() {};

    // Branch
    build_branch(builder, cond, then_block, else_block ? else_block : merge_block);

    // Generate then branch
    ir_builder_set_insert_point(builder, then_block);
    if (!ir_builder_translate_stmt(builder, if_stmt->then_branch, symbols)) {
        restore_defer_stack();
        release_defer_snapshot();
        return false;
    }
    restore_defer_stack();
    if (!ir_builder_block_has_terminator(builder)) {
        build_jump(builder, merge_block);
    }

    // Generate else branch if present
    if (else_block) {
        ir_builder_set_insert_point(builder, else_block);
        if (!ir_builder_translate_stmt(builder, if_stmt->else_branch, symbols)) {
            restore_defer_stack();
            release_defer_snapshot();
            return false;
        }
        restore_defer_stack();
        if (!ir_builder_block_has_terminator(builder)) {
            build_jump(builder, merge_block);
        }
    }

    // Continue at merge block
    restore_defer_stack();
    release_defer_snapshot();
    ir_builder_set_insert_point(builder, merge_block);
    return true;
}

static bool translate_while_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTWhileStmt const* while_stmt = &stmt->as.while_stmt;

    IRBasicBlock* cond_block = ir_builder_create_block(builder, "while.cond");
    IRBasicBlock* body_block = ir_builder_create_block(builder, "while.body");
    IRBasicBlock* end_block = ir_builder_create_block(builder, "while.end");

    // Jump to condition
    build_jump(builder, cond_block);

    // Condition block
    ir_builder_set_insert_point(builder, cond_block);
    IRValue* cond = ir_builder_translate_expr(builder, while_stmt->condition, symbols);
    if (!cond) {
        return false;
    }
    build_branch(builder, cond, body_block, end_block);

    // Body block with break/continue support
    IRBasicBlock* old_break = builder->break_target;
    IRBasicBlock* old_continue = builder->continue_target;
    size_t const old_break_defer_depth = builder->break_defer_depth;
    size_t const old_continue_defer_depth = builder->continue_defer_depth;
    builder->break_target = end_block;
    builder->continue_target = cond_block;
    builder->break_defer_depth = builder->block_depth + 1;
    builder->continue_defer_depth = builder->block_depth + 1;

    ir_builder_set_insert_point(builder, body_block);
    bool const success = ir_builder_translate_stmt(builder, while_stmt->body, symbols);

    builder->break_target = old_break;
    builder->continue_target = old_continue;
    builder->break_defer_depth = old_break_defer_depth;
    builder->continue_defer_depth = old_continue_defer_depth;

    if (!success) {
        return false;
    }

    if (!ir_builder_block_has_terminator(builder)) {
        build_jump(builder, cond_block);
    }

    // Continue at end block
    ir_builder_set_insert_point(builder, end_block);
    return true;
}

static bool translate_for_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTForStmt const* for_stmt = &stmt->as.for_stmt;

    // Enter an explicit for-loop scope for IR translation.
    bool entered_scope = false;
    if (symbols && symbols->current_scope) {
        entered_scope = (symbol_table_enter_scope(symbols, SCOPE_LOOP, "for") != nullptr);
    }

    // Push IR-level scope watermark for the loop's variable bindings.
    ir_builder_push_scope(builder);

    // Init
    if (for_stmt->init) {
        if (!ir_builder_translate_stmt(builder, for_stmt->init, symbols)) {
            ir_builder_pop_scope(builder);
            if (entered_scope) {
                symbol_table_exit_scope(symbols);
            }
            return false;
        }
    }

    IRBasicBlock* cond_block = ir_builder_create_block(builder, "for.cond");
    IRBasicBlock* body_block = ir_builder_create_block(builder, "for.body");
    IRBasicBlock* inc_block = ir_builder_create_block(builder, "for.inc");
    IRBasicBlock* end_block = ir_builder_create_block(builder, "for.end");

    build_jump(builder, cond_block);

    // Condition
    ir_builder_set_insert_point(builder, cond_block);
    if (for_stmt->condition) {
        IRValue* cond = ir_builder_translate_expr(builder, for_stmt->condition, symbols);
        if (!cond) {
            ir_builder_pop_scope(builder);
            if (entered_scope) {
                symbol_table_exit_scope(symbols);
            }
            return false;
        }
        build_branch(builder, cond, body_block, end_block);
    } else {
        build_jump(builder, body_block);
    }

    // Body
    IRBasicBlock* old_break = builder->break_target;
    IRBasicBlock* old_continue = builder->continue_target;
    size_t const old_break_defer_depth = builder->break_defer_depth;
    size_t const old_continue_defer_depth = builder->continue_defer_depth;
    builder->break_target = end_block;
    builder->continue_target = inc_block;
    builder->break_defer_depth = builder->block_depth + 1;
    builder->continue_defer_depth = builder->block_depth + 1;

    ir_builder_set_insert_point(builder, body_block);
    bool const success = ir_builder_translate_stmt(builder, for_stmt->body, symbols);

    if (!success) {
        builder->break_target = old_break;
        builder->continue_target = old_continue;
        builder->break_defer_depth = old_break_defer_depth;
        builder->continue_defer_depth = old_continue_defer_depth;
        ir_builder_pop_scope(builder);
        if (entered_scope) {
            symbol_table_exit_scope(symbols);
        }
        return false;
    }

    if (!ir_builder_block_has_terminator(builder)) {
        build_jump(builder, inc_block);
    }

    // Increment
    ir_builder_set_insert_point(builder, inc_block);
    if (for_stmt->increment) {
        ir_builder_translate_expr(builder, for_stmt->increment, symbols);
    }
    build_jump(builder, cond_block);

    builder->break_target = old_break;
    builder->continue_target = old_continue;
    builder->break_defer_depth = old_break_defer_depth;
    builder->continue_defer_depth = old_continue_defer_depth;

    ir_builder_set_insert_point(builder, end_block);

    ir_builder_pop_scope(builder);
    // Restore the scope
    if (entered_scope) {
        symbol_table_exit_scope(symbols);
    }
    return true;
}

#ifdef VJ_CPP_PRODUCT_EXECUTION
static bool translate_checked_array_for_in(IRBuilder* builder, const ASTForInStmt* loop,
                                          SymbolTable* symbols) {
    symbol_table_enter_scope(symbols, SCOPE_BLOCK, "for_in");
    struct LoopScope {
        IRBuilder* builder;
        SymbolTable* symbols;
        IRBasicBlock* break_target;
        IRBasicBlock* continue_target;
        size_t break_depth, continue_depth;
        ~LoopScope() {
            builder->break_target = break_target;
            builder->continue_target = continue_target;
            builder->break_defer_depth = break_depth;
            builder->continue_defer_depth = continue_depth;
            symbol_table_exit_scope(symbols);
        }
    } scope{builder, symbols, builder->break_target, builder->continue_target,
            builder->break_defer_depth, builder->continue_defer_depth};
    auto* collection = ir_builder_translate_expr(builder, loop->iterable, symbols);
    if (!collection || !collection->type || collection->type->kind != IR_TYPE_ARRAY) {
        ir_builder_set_error(builder, "C++ for-in requires a checked array collection");
        return false;
    }
    const auto emit = [&](IROpcode opcode, IRType* type, IRValue* first, IRValue* second = nullptr) -> IRValue* {
        if (!type || !first) {
            ir_builder_set_error(builder, "Checked array iteration has incomplete type metadata");
            return nullptr;
        }
        auto* instruction = ir_inst_create(opcode, type);
        if (!instruction) {
            ir_builder_set_error(builder, "Cannot allocate checked array iteration instruction");
            return nullptr;
        }
        ir_block_append_inst(builder->current_block, instruction);
        ir_inst_add_operand(instruction, first);
        if (second) ir_inst_add_operand(instruction, second);
        auto* result = ir_builder_create_temp(builder, type);
        if (!result) {
            ir_builder_set_error(builder, "Cannot allocate checked array iteration value");
            return nullptr;
        }
        instruction->result = result;
        result->reg.def = instruction;
        return result;
    };
    auto* snapshot = emit(IR_COPY, collection->type, collection);
    if (!snapshot) return false;
    auto* integer = ir_type_create_primitive(IR_TYPE_I64);
    if (!integer) {
        ir_builder_set_error(builder, "Cannot allocate checked array iteration state");
        return false;
    }
    const auto type_count = builder->module->type_count;
    ir_builder_track_type(builder, integer);
    if (builder->has_error) {
        if (builder->module->type_count == type_count) vj_heap_free(integer);
        return false;
    }
    auto* length = emit(IR_ARRAY_LEN, integer, snapshot);
    if (!length) return false;
    auto* index_slot = build_alloca(builder, integer, ir_builder_gen_temp_name(builder));
    if (!index_slot) return false;
    auto* zero = ir_value_create_const_int(0, IR_TYPE_I64);
    if (!zero) {
        ir_builder_set_error(builder, "Cannot allocate checked array iteration index");
        return false;
    }
    ir_module_register_owned_value(builder->module, zero);
    build_store(builder, zero, index_slot);
    auto* condition = ir_builder_create_block(builder, "array.for.cond");
    auto* body = ir_builder_create_block(builder, "array.for.body");
    auto* increment = ir_builder_create_block(builder, "array.for.inc");
    auto* end = ir_builder_create_block(builder, "array.for.end");
    if (!condition || !body || !increment || !end) {
        ir_builder_set_error(builder, "Cannot allocate checked array iteration blocks");
        return false;
    }
    build_jump(builder, condition);
    ir_builder_set_insert_point(builder, condition);
    auto* index = build_load(builder, index_slot);
    auto* predicate = index ? build_cmp(builder, IR_CMP_LT, index, length) : nullptr;
    if (!predicate) return false;
    build_branch(builder, predicate, body, end);
    builder->break_target = end;
    builder->continue_target = increment;
    builder->break_defer_depth = builder->block_depth + 1;
    builder->continue_defer_depth = builder->block_depth + 1;
    ir_builder_set_insert_point(builder, body);
    auto* element = emit(IR_ARRAY_GET, collection->type->array.element_type, snapshot, index);
    if (!element || !loop->pattern ||
        !translate_binding_pattern(builder, loop->pattern, element, symbols, IR_PATTERN_DECLARE, false) ||
        !ir_builder_translate_stmt(builder, loop->body, symbols)) return false;
    if (!ir_builder_block_has_terminator(builder)) build_jump(builder, increment);
    ir_builder_set_insert_point(builder, increment);
    auto* current = build_load(builder, index_slot);
    if (!current) return false;
    auto* one = ir_value_create_const_int(1, IR_TYPE_I64);
    if (!one) { ir_builder_set_error(builder, "Cannot allocate iteration increment constant"); return false; }
    ir_module_register_owned_value(builder->module, one);
    auto* next = build_binop(builder, IR_ADD, current, one);
    if (!next) return false;
    build_store(builder, next, index_slot);
    build_jump(builder, condition);
    ir_builder_set_insert_point(builder, end);
    return !builder->has_error;
}
#endif

static bool translate_for_in_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTForInStmt const* for_in = &stmt->as.for_in;

    // For range-based for-in (for i in start..end)
    // Transform to equivalent C-style for loop:
    // let i = start; while (i < end) { body; i = i + 1 }

    if (for_in->range_end) {
        // This is a range: for i in start..end
        // NOTE: Ranges with destructuring patterns don't make sense, so var_name is expected
        if (!for_in->pattern || for_in->pattern->kind != PATTERN_IDENTIFIER) {
            ir_builder_set_error(builder,
                                 "Range syntax cannot be used with destructuring patterns");
            return false;
        }

        IRType* int_type = ir_type_create_primitive(IR_TYPE_I64);

        // Enter a new scope for the loop variable
        symbol_table_enter_scope(symbols, SCOPE_BLOCK, "for_in");

        // Create null-terminated name
        char name_buf[256];
        size_t const len = for_in->pattern->as.identifier.name_length < 255
                               ? for_in->pattern->as.identifier.name_length
                               : 255;
        memcpy(name_buf, for_in->pattern->as.identifier.name, len);
        name_buf[len] = '\0';

        // Define the loop variable in the current scope
        SourceLocation const loc = {};  // Zero-initialized location
        const Symbol* sym = symbol_table_define(symbols, name_buf, SYMBOL_VARIABLE, 0, loc);
        if (!sym) {
            symbol_table_exit_scope(symbols);
            ir_builder_set_error(builder, "Failed to define loop variable: %s", name_buf);
            return false;
        }

        // Allocate loop variable
        IRValue* var_ptr = build_alloca(builder, int_type, name_buf);

        // Register the IR value for the symbol
        ir_builder_set_symbol_value(builder, sym, var_ptr);
        ir_builder_set_local_var(builder, name_buf, var_ptr);

        // Store start value
        IRValue* start = ir_builder_translate_expr(builder, for_in->iterable, symbols);
        if (!start) {
            symbol_table_exit_scope(symbols);
            return false;
        }
        build_store(builder, start, var_ptr);

        // Get end value
        IRValue* end = ir_builder_translate_expr(builder, for_in->range_end, symbols);
        if (!end) {
            symbol_table_exit_scope(symbols);
            return false;
        }

        // Create blocks
        IRBasicBlock* cond_block = ir_builder_create_block(builder, "forin.cond");
        IRBasicBlock* body_block = ir_builder_create_block(builder, "forin.body");
        IRBasicBlock* inc_block = ir_builder_create_block(builder, "forin.inc");
        IRBasicBlock* end_block = ir_builder_create_block(builder, "forin.end");

        build_jump(builder, cond_block);

        // Condition: i < end (or i <= end for inclusive)
        ir_builder_set_insert_point(builder, cond_block);
        IRValue* current = build_load(builder, var_ptr);
        IROpcode const cmp_op = for_in->range_inclusive ? IR_CMP_LE : IR_CMP_LT;
        IRValue* cond = build_cmp(builder, cmp_op, current, end);
        build_branch(builder, cond, body_block, end_block);

        // Body
        IRBasicBlock* old_break = builder->break_target;
        IRBasicBlock* old_continue = builder->continue_target;
        size_t const old_break_defer_depth = builder->break_defer_depth;
        size_t const old_continue_defer_depth = builder->continue_defer_depth;
        builder->break_target = end_block;
        builder->continue_target = inc_block;
        builder->break_defer_depth = builder->block_depth + 1;
        builder->continue_defer_depth = builder->block_depth + 1;

        ir_builder_set_insert_point(builder, body_block);
        bool const success = ir_builder_translate_stmt(builder, for_in->body, symbols);

        if (!success) {
            builder->break_target = old_break;
            builder->continue_target = old_continue;
            builder->break_defer_depth = old_break_defer_depth;
            builder->continue_defer_depth = old_continue_defer_depth;
            symbol_table_exit_scope(symbols);
            return false;
        }

        if (!ir_builder_block_has_terminator(builder)) {
            build_jump(builder, inc_block);
        }

        // Increment: i = i + 1
        ir_builder_set_insert_point(builder, inc_block);
        IRValue* val = build_load(builder, var_ptr);
        IRValue* one = ir_value_create_const_int(1, IR_TYPE_I64);
        IRValue* inc = build_binop(builder, IR_ADD, val, one);
        build_store(builder, inc, var_ptr);
        build_jump(builder, cond_block);

        builder->break_target = old_break;
        builder->continue_target = old_continue;
        builder->break_defer_depth = old_break_defer_depth;
        builder->continue_defer_depth = old_continue_defer_depth;

        ir_builder_set_insert_point(builder, end_block);

        // Exit the for-in scope
        symbol_table_exit_scope(symbols);
        return true;
    }
#ifdef VJ_CPP_PRODUCT_EXECUTION
    return translate_checked_array_for_in(builder, for_in, symbols);
#endif
    // Collection iteration with iterator protocol
    // for x in collection { } or for (a, b) in collection { }

    // Enter a new scope for the loop variables
    symbol_table_enter_scope(symbols, SCOPE_BLOCK, "for_in");

    // Translate the collection expression
    IRValue* collection = ir_builder_translate_expr(builder, for_in->iterable, symbols);
    if (!collection) {
        symbol_table_exit_scope(symbols);
        return false;
    }

    // Create iterator from collection: iter = collection.iter()
    IRValue* iterator = ir_value_create_register(ir_type_create_primitive(IR_TYPE_I64),
                                                 ir_builder_gen_temp_name(builder));
    IRInstruction* iter_new = ir_inst_create(IR_ITER_NEW, iterator->type);
    iter_new->result = iterator;
    iterator->reg.def = iter_new;
    ir_inst_add_operand(iter_new, collection);
    ir_block_append_inst(builder->current_block, iter_new);

    // Create blocks for iteration
    IRBasicBlock* cond_block = ir_builder_create_block(builder, "forin.cond");
    IRBasicBlock* body_block = ir_builder_create_block(builder, "forin.body");
    IRBasicBlock* end_block = ir_builder_create_block(builder, "forin.end");

    build_jump(builder, cond_block);

    // Condition block: call iterator.next()
    ir_builder_set_insert_point(builder, cond_block);

    // next() returns (has_value: bool, value: T). Preserve the semantic
    // element type when the collection is statically typed so struct
    // patterns retain field metadata; dynamic collections remain `any`.
    IRType* bool_type = ir_type_create_primitive(IR_TYPE_I1);
    IRValue* has_value = ir_value_create_register(bool_type, ir_builder_gen_temp_name(builder));
    IRType* iter_element_type = ir_type_create_primitive(IR_TYPE_ANY);
    Type const* iterable_type =
        for_in->iterable ? type_resolve(for_in->iterable->inferred_type) : nullptr;
    const TypeArray* iterable_array =
        iterable_type ? vj::TypeView(iterable_type).as_array() : nullptr;
    if (iterable_array && iterable_array->element_type) {
        IRType* precise_element =
            ir_builder_ast_type_to_ir(builder, type_resolve(iterable_array->element_type));
        if (precise_element) {
            iter_element_type = precise_element;
        }
    }
    IRValue* iter_value =
        ir_value_create_register(iter_element_type, ir_builder_gen_temp_name(builder));

    IRInstruction* iter_next = ir_inst_create(IR_ITER_NEXT, bool_type);
    iter_next->result = has_value;  // First result: bool
    has_value->reg.def = iter_next;
    iter_next->secondary_result = iter_value;
    iter_value->reg.def = iter_next;
    ir_inst_add_operand(iter_next, iterator);
    ir_block_append_inst(builder->current_block, iter_next);

    build_branch(builder, has_value, body_block, end_block);

    // Body block
    IRBasicBlock* old_break = builder->break_target;
    IRBasicBlock* old_continue = builder->continue_target;
    size_t const old_break_defer_depth = builder->break_defer_depth;
    size_t const old_continue_defer_depth = builder->continue_defer_depth;
    builder->break_target = end_block;
    builder->continue_target = cond_block;
    builder->break_defer_depth = builder->block_depth + 1;
    builder->continue_defer_depth = builder->block_depth + 1;

    ir_builder_set_insert_point(builder, body_block);

    if (!for_in->pattern || !translate_binding_pattern(builder, for_in->pattern, iter_value,
                                                       symbols, IR_PATTERN_DECLARE, false)) {
        builder->break_target = old_break;
        builder->continue_target = old_continue;
        builder->break_defer_depth = old_break_defer_depth;
        builder->continue_defer_depth = old_continue_defer_depth;
        symbol_table_exit_scope(symbols);
        if (!builder->error_message) {
            ir_builder_set_error(builder, "Invalid binding pattern in for-in loop");
        }
        return false;
    }

    // Translate loop body
    bool const success = ir_builder_translate_stmt(builder, for_in->body, symbols);

    if (!success) {
        builder->break_target = old_break;
        builder->continue_target = old_continue;
        builder->break_defer_depth = old_break_defer_depth;
        builder->continue_defer_depth = old_continue_defer_depth;
        symbol_table_exit_scope(symbols);
        return false;
    }

    if (!ir_builder_block_has_terminator(builder)) {
        build_jump(builder, cond_block);
    }

    builder->break_target = old_break;
    builder->continue_target = old_continue;
    builder->break_defer_depth = old_break_defer_depth;
    builder->continue_defer_depth = old_continue_defer_depth;

    // End block - close iterator
    ir_builder_set_insert_point(builder, end_block);
    IRInstruction* iter_close = ir_inst_create(IR_ITER_CLOSE, nullptr);
    ir_inst_add_operand(iter_close, iterator);
    ir_block_append_inst(builder->current_block, iter_close);

    symbol_table_exit_scope(symbols);
    return true;
}

static bool translate_return_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTReturnStmt const* ret = &stmt->as.return_stmt;

    IRValue* return_value = nullptr;
    if (ret->value) {
        IRValue* val = ir_builder_translate_expr(builder, ret->value, symbols);
        if (!val) {
            Type* semantic_return_type =
                ir_builder_get_semantic_expr_type(builder, ret->value, symbols);
            Type const* resolved_return_type = semantic_return_type
                                                    ? type_resolve(semantic_return_type)
                                                    : nullptr;
            if (resolved_return_type &&
                vj::TypeView(resolved_return_type).kind() == vj::TypeKindEnum::Never) {
                // A `never` expression has already emitted its call and cannot
                // produce a return value. Keep the IR block well-formed with
                // a typed fallback; execution cannot reach it.
                auto const function_return = vj::IRTypeView{
                    ir_function_completion_type(builder->current_function)};
                if (!function_return || function_return.is_void()) {
                    build_return_void(builder);
                } else {
                    IRValue* zero = ir_value_create_const_int(
                        0, static_cast<IRTypeKind>(function_return.kind()));
                    build_return(builder, zero);
                }
                return true;
            }
            if (!builder->has_error) {
                ir_builder_set_error(builder, "Failed to translate return value in %s (expr=%d)",
                                     builder->current_function && builder->current_function->name
                                         ? builder->current_function->name
                                         : "<unknown>",
                                     ret->value ? (int)ret->value->type : -1);
            }
            return false;
        }
        val = materialize_aggregate_call_result(builder, ret->value, val, "ret.struct");
        if (!val) {
            if (!builder->has_error) {
                ir_builder_set_error(builder, "Failed to materialize return value");
            }
            return false;
        }

        Type* declared_return_type = nullptr;
        if (builder->current_ast_function) {
            const ASTFuncDecl* function = builder->current_ast_function;
            if (function->return_type_expr &&
                function->return_type_expr->kind == AST_TYPE_NAMED) {
                declared_return_type = ir_builder_resolve_semantic_type_name(
                    builder, symbols, function->return_type_expr->as.named.name,
                    function->return_type_expr->as.named.length);
            } else if (function->return_type && function->return_type_length > 0) {
                declared_return_type = ir_builder_resolve_semantic_type_name(
                    builder, symbols, function->return_type, function->return_type_length);
            }
        }
        declared_return_type = declared_return_type ? type_resolve(declared_return_type) : nullptr;
        Type* actual_return_type =
            ir_builder_get_semantic_expr_type(builder, ret->value, symbols);
        const bool declared_interface =
            declared_return_type &&
            vj::TypeView(declared_return_type).kind() == vj::TypeKindEnum::Interface;
        Type* resolved_actual_return_type = actual_return_type ? type_resolve(actual_return_type) : nullptr;
        if (declared_return_type && actual_return_type &&
            declared_interface && resolved_actual_return_type &&
            vj::TypeView(resolved_actual_return_type).kind() == vj::TypeKindEnum::Struct &&
            type_struct_implements(resolved_actual_return_type, declared_return_type)) {
            IRValue* wrapped = ir_builder_wrap_concrete_as_interface(
                builder, symbols, declared_return_type, actual_return_type, val);
            if (!wrapped) return false;
            val = wrapped;
        }
#ifdef VJ_CPP_PRODUCT_EXECUTION
        IRType* expected = ir_function_completion_type(builder->current_function);
        if (expected && expected->kind == IR_TYPE_NULLABLE && expected->nullable_inner &&
            (ret->value->type == EXPR_NULL ||
             (val->type && val->type->kind == expected->nullable_inner->kind &&
              (val->type->kind == IR_TYPE_I1 || val->type->kind == IR_TYPE_I64 ||
               val->type->kind == IR_TYPE_F64 || val->type->kind == IR_TYPE_STRING ||
               val->type->kind == IR_TYPE_BYTES || val->type->kind == IR_TYPE_ARRAY)))) {
            IRInstruction* conversion = ir_inst_create(
                ret->value->type == EXPR_NULL ? IR_OPTIONAL_NONE : IR_OPTIONAL_WRAP, expected);
            if (!conversion) { ir_builder_set_error(builder, "Cannot allocate checked optional return"); return false; }
            ir_block_append_inst(builder->current_block, conversion);
            IRValue* optional = ir_builder_create_temp(builder, expected);
            if (!optional) { ir_builder_set_error(builder, "Cannot allocate optional return value"); return false; }
            conversion->result = optional; optional->reg.def = conversion;
            if (ret->value->type != EXPR_NULL) ir_inst_add_operand(conversion, val);
            val = optional;
        }
#endif
        return_value = val;
    }

    // Return expressions are evaluated before cleanup, and each defer is
    // removed before it is translated. This preserves the language contract
    // and prevents block-exit cleanup from executing the same defer again.
    // A return from a catch body must execute all enclosing finally bodies
    // before terminating the function. The catch frame itself is disarmed by
    // the native catch-begin lowering, while the VM has already transferred
    // out of the exception frame before entering the catch body.
    size_t const active_finally_count = builder->catch_finally_stack_top;
    if (active_finally_count > 0) {
        if (!execute_and_pop_unwound_defers(builder, builder->block_depth, symbols)) {
            return false;
        }
        if (ir_builder_block_has_terminator(builder)) {
            return true;
        }
    }
    for (size_t i = active_finally_count; i > 0; --i) {
        ASTStmt* finally_body = builder->catch_finally_stack[i - 1].finally_body;
        builder->catch_finally_stack_top = i - 1;
        if (builder->catch_finally_stack[i - 1].handler_active) {
            IRInstruction* disarm =
                ir_inst_create(IR_TRY_DISARM, ir_type_create_primitive(IR_TYPE_VOID));
            ir_block_append_inst(builder->current_block, disarm);
        }
        if (finally_body && !ir_builder_translate_stmt(builder, finally_body, symbols)) {
            builder->catch_finally_stack_top = active_finally_count;
            return false;
        }
        if (ir_builder_block_has_terminator(builder)) {
            builder->catch_finally_stack_top = active_finally_count;
            return true;
        }
    }
    builder->catch_finally_stack_top = active_finally_count;

    if (!execute_and_pop_unwound_defers(builder, 0, symbols)) {
        return false;
    }
    if (ir_builder_block_has_terminator(builder)) {
        return true;
    }

    if (return_value) {
        build_return(builder, return_value);
    } else {
        build_return_void(builder);
    }

    return true;
}

static bool translate_break_stmt(IRBuilder* builder, SymbolTable* symbols) {
    if (!builder->break_target) {
        ir_builder_set_error(builder, "Break outside of loop");
        return false;
    }

    // A break may leave one or more active try/finally regions before it
    // reaches the loop target. Execute those finally bodies explicitly, just
    // like a return, and disarm the corresponding handler so the normal jump
    // cannot trigger the same cleanup a second time.
    size_t const active_finally_count = builder->catch_finally_stack_top;
    if (active_finally_count > 0) {
        if (!execute_and_pop_unwound_defers(builder, builder->block_depth, symbols)) {
            return false;
        }
        if (ir_builder_block_has_terminator(builder)) {
            return true;
        }
    }
    for (size_t i = active_finally_count; i > 0; --i) {
        ASTStmt* finally_body = builder->catch_finally_stack[i - 1].finally_body;
        builder->catch_finally_stack_top = i - 1;
        if (builder->catch_finally_stack[i - 1].handler_active) {
            IRInstruction* disarm =
                ir_inst_create(IR_TRY_DISARM, ir_type_create_primitive(IR_TYPE_VOID));
            ir_block_append_inst(builder->current_block, disarm);
        }
        if (finally_body && !ir_builder_translate_stmt(builder, finally_body, symbols)) {
            builder->catch_finally_stack_top = active_finally_count;
            return false;
        }
        if (ir_builder_block_has_terminator(builder)) {
            builder->catch_finally_stack_top = active_finally_count;
            return true;
        }
    }
    builder->catch_finally_stack_top = active_finally_count;

    if (!execute_and_pop_unwound_defers(builder, builder->break_defer_depth, symbols)) {
        return false;
    }
    if (ir_builder_block_has_terminator(builder)) {
        return true;
    }
    build_jump(builder, builder->break_target);
    return true;
}

static bool translate_continue_stmt(IRBuilder* builder, SymbolTable* symbols) {
    if (!builder->continue_target) {
        ir_builder_set_error(builder, "Continue outside of loop");
        return false;
    }

    // Continue can leave active try/finally regions before reaching the loop
    // condition or increment target. Preserve the same finally semantics as
    // return and break, and disarm each handler before transferring control.
    size_t const active_finally_count = builder->catch_finally_stack_top;
    if (active_finally_count > 0) {
        if (!execute_and_pop_unwound_defers(builder, builder->block_depth, symbols)) {
            return false;
        }
        if (ir_builder_block_has_terminator(builder)) {
            return true;
        }
    }
    for (size_t i = active_finally_count; i > 0; --i) {
        ASTStmt* finally_body = builder->catch_finally_stack[i - 1].finally_body;
        builder->catch_finally_stack_top = i - 1;
        if (builder->catch_finally_stack[i - 1].handler_active) {
            IRInstruction* disarm =
                ir_inst_create(IR_TRY_DISARM, ir_type_create_primitive(IR_TYPE_VOID));
            ir_block_append_inst(builder->current_block, disarm);
        }
        if (finally_body && !ir_builder_translate_stmt(builder, finally_body, symbols)) {
            builder->catch_finally_stack_top = active_finally_count;
            return false;
        }
        if (ir_builder_block_has_terminator(builder)) {
            builder->catch_finally_stack_top = active_finally_count;
            return true;
        }
    }
    builder->catch_finally_stack_top = active_finally_count;

    if (!execute_and_pop_unwound_defers(builder, builder->continue_defer_depth, symbols)) {
        return false;
    }
    if (ir_builder_block_has_terminator(builder)) {
        return true;
    }
    build_jump(builder, builder->continue_target);
    return true;
}

static size_t ir_builder_append_ast_type_identity(const ASTTypeExpr* type, char* buffer,
                                                  size_t capacity, size_t offset) {
    if (!type || !buffer || offset >= capacity) return offset;
    switch (type->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM: {
            int const written = snprintf(buffer + offset, capacity - offset, "%.*s",
                                         (int)type->as.named.length, type->as.named.name);
            return written > 0 ? offset + (size_t)written : offset;
        }
        case AST_TYPE_APPLIED:
            offset = ir_builder_append_ast_type_identity(type->as.applied.base, buffer, capacity,
                                                         offset);
            if (offset < capacity) {
                offset += (size_t)snprintf(buffer + offset, capacity - offset, "<");
            }
            for (size_t i = 0; i < type->as.applied.arg_count; ++i) {
                if (i > 0 && offset < capacity) {
                    offset += (size_t)snprintf(buffer + offset, capacity - offset, ",");
                }
                offset = ir_builder_append_ast_type_identity(type->as.applied.type_args[i], buffer,
                                                             capacity, offset);
            }
            if (offset < capacity) {
                offset += (size_t)snprintf(buffer + offset, capacity - offset, ">");
            }
            return offset;
        case AST_TYPE_ARRAY:
            if (offset < capacity) {
                offset += (size_t)snprintf(buffer + offset, capacity - offset, "[");
            }
            offset = ir_builder_append_ast_type_identity(type->as.array.element_type, buffer,
                                                         capacity, offset);
            if (offset < capacity) {
                offset += (size_t)snprintf(buffer + offset, capacity - offset, "]");
            }
            return offset;
        case AST_TYPE_NULLABLE:
            offset = ir_builder_append_ast_type_identity(type->as.nullable.inner, buffer, capacity,
                                                         offset);
            if (offset < capacity) {
                offset += (size_t)snprintf(buffer + offset, capacity - offset, "?");
            }
            return offset;
        case AST_TYPE_UNION:
            for (size_t i = 0; i < type->as.union_type.member_count; ++i) {
                if (i > 0 && offset < capacity) {
                    offset += (size_t)snprintf(buffer + offset, capacity - offset, "|");
                }
                offset = ir_builder_append_ast_type_identity(type->as.union_type.members[i], buffer,
                                                             capacity, offset);
            }
            return offset;
        default:
            return offset;
    }
}

static size_t ir_builder_append_exception_type_identity(IRBuilder* builder,
                                                        const ASTTypeExpr* type, char* buffer,
                                                        size_t capacity, size_t offset) {
    if (!builder || !type || !buffer || offset >= capacity) {
        return offset;
    }

    if (type->kind == AST_TYPE_APPLIED) {
        IRType const* resolved_base = ir_builder_resolve_type_expr(builder, type->as.applied.base);
        auto const resolved_base_view = vj::IRTypeView{resolved_base};
        std::string_view const resolved_base_name = resolved_base_view.name();
        if (resolved_base_view.is_struct() && !resolved_base_name.empty()) {
            size_t const generic_open = resolved_base_name.find('<');
            size_t const base_length = generic_open == std::string_view::npos
                                           ? resolved_base_name.size()
                                           : generic_open;
            int const written = snprintf(buffer + offset, capacity - offset, "%.*s",
                                         (int)base_length, resolved_base_name.data());
            if (written > 0) {
                offset += (size_t)written;
            }
        } else {
            offset = ir_builder_append_exception_type_identity(
                builder, type->as.applied.base, buffer, capacity, offset);
        }

        if (offset < capacity) {
            offset += (size_t)snprintf(buffer + offset, capacity - offset, "<");
        }
        for (size_t i = 0; i < type->as.applied.arg_count; ++i) {
            if (i > 0 && offset < capacity) {
                offset += (size_t)snprintf(buffer + offset, capacity - offset, ",");
            }
            offset = ir_builder_append_exception_type_identity(
                builder, type->as.applied.type_args[i], buffer, capacity, offset);
        }
        if (offset < capacity) {
            offset += (size_t)snprintf(buffer + offset, capacity - offset, ">");
        }
        return offset;
    }

    if (type->kind == AST_TYPE_NAMED || type->kind == AST_TYPE_PRIMITIVE ||
        type->kind == AST_TYPE_GENERIC_PARAM) {
        IRType const* resolved = ir_builder_resolve_type_expr(builder, type);
        auto const resolved_view = vj::IRTypeView{resolved};
        std::string_view const resolved_name = resolved_view.name();
        if (resolved_view.is_struct() && !resolved_name.empty()) {
            int const written = snprintf(buffer + offset, capacity - offset, "%.*s",
                                         (int)resolved_name.size(), resolved_name.data());
            return written > 0 ? offset + (size_t)written : offset;
        }
    }

    return ir_builder_append_ast_type_identity(type, buffer, capacity, offset);
}

static void ir_builder_append_unique_exception_identity(std::vector<std::string>* identities,
                                                        std::string identity) {
    if (!identities || identity.empty()) {
        return;
    }
    if (std::find(identities->begin(), identities->end(), identity) == identities->end()) {
        identities->push_back(std::move(identity));
    }
}

static void ir_builder_collect_exception_type_identities(
    IRBuilder* builder, const ASTTypeExpr* type, std::vector<std::string>* identities) {
    if (!builder || !type || !identities) {
        return;
    }

    if (type->kind == AST_TYPE_APPLIED) {
        std::vector<std::string> base_identities;
        ir_builder_collect_exception_type_identities(builder, type->as.applied.base,
                                                     &base_identities);
        if (base_identities.empty()) {
            return;
        }

        std::vector<std::vector<std::string>> argument_identities;
        argument_identities.reserve(type->as.applied.arg_count);
        for (size_t i = 0; i < type->as.applied.arg_count; ++i) {
            argument_identities.emplace_back();
            ir_builder_collect_exception_type_identities(
                builder, type->as.applied.type_args[i], &argument_identities.back());
            if (argument_identities.back().empty()) {
                return;
            }
        }

        std::vector<std::string> combinations;
        for (const std::string& base : base_identities) {
            size_t const generic_start = base.find('<');
            combinations.push_back(generic_start == std::string::npos
                                       ? base
                                       : base.substr(0, generic_start));
        }
        for (const std::vector<std::string>& arguments : argument_identities) {
            std::vector<std::string> next;
            for (const std::string& prefix : combinations) {
                for (const std::string& argument : arguments) {
                    std::string identity = prefix;
                    identity += '<';
                    identity += argument;
                    identity += '>';
                    next.push_back(std::move(identity));
                }
            }
            combinations = std::move(next);
        }
        for (std::string& combination : combinations) {
            ir_builder_append_unique_exception_identity(identities, std::move(combination));
        }
        return;
    }

    if (type->kind == AST_TYPE_NULLABLE) {
        std::vector<std::string> inner_identities;
        ir_builder_collect_exception_type_identities(builder, type->as.nullable.inner,
                                                     &inner_identities);
        for (const std::string& inner : inner_identities) {
            ir_builder_append_unique_exception_identity(identities, inner);
            ir_builder_append_unique_exception_identity(identities, inner + "?");
        }
        return;
    }

    if (type->kind == AST_TYPE_UNION) {
        for (size_t i = 0; i < type->as.union_type.member_count; ++i) {
            ir_builder_collect_exception_type_identities(
                builder, type->as.union_type.members[i], identities);
        }
        return;
    }

    if (type->kind == AST_TYPE_ARRAY) {
        std::vector<std::string> element_identities;
        ir_builder_collect_exception_type_identities(builder, type->as.array.element_type,
                                                     &element_identities);
        for (const std::string& element : element_identities) {
            ir_builder_append_unique_exception_identity(identities, "[" + element + "]");
        }
        return;
    }

    char identity[512] = {0};
    size_t const length =
        ir_builder_append_exception_type_identity(builder, type, identity, sizeof(identity), 0);
    if (length > 0 && length < sizeof(identity)) {
        ir_builder_append_unique_exception_identity(identities,
                                                    std::string(identity, length));
    }
}

static bool translate_try_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTTryCatchStmt const* try_stmt = &stmt->as.try_catch;

    auto exception_type_id_for_name = [](const char* name, size_t length) -> uint32_t {
        if (length == 6 && strncmp(name, "string", length) == 0) {
            return VJ_THROWN_VALUE_STRING;
        }
        if (length == 3 && strncmp(name, "int", length) == 0) {
            return VJ_THROWN_VALUE_INT;
        }
        if (length == 5 && strncmp(name, "float", length) == 0) {
            return VJ_THROWN_VALUE_FLOAT;
        }
        if (length == 4 && strncmp(name, "bool", length) == 0) {
            return VJ_THROWN_VALUE_BOOL;
        }
        if (length == 5 && strncmp(name, "array", length) == 0) {
            return VJ_THROWN_VALUE_ARRAY;
        }
        if (length == 4 && strncmp(name, "null", length) == 0) {
            return VJ_THROWN_VALUE_NULL;
        }
        if (length == 6 && strncmp(name, "object", length) == 0) {
            return VJ_THROWN_VALUE_OBJECT;
        }
        if (length == 8 && strncmp(name, "function", length) == 0) {
            return VJ_THROWN_VALUE_FUNCTION;
        }
        return vj_user_exception_type_id(name, length);
    };

    // Create exception table if it doesn't exist
    if (!builder->current_function->exception_table) {
        builder->current_function->exception_table = ir_exception_table_create();
    }

    // Create basic blocks
    IRBasicBlock* try_begin = ir_builder_create_block(builder, "try.begin");
    IRBasicBlock* try_body = ir_builder_create_block(builder, "try.body");
    IRBasicBlock* try_end = ir_builder_create_block(builder, "try.end");
    IRBasicBlock* after_try = ir_builder_create_block(builder, "after.try");

    // Create exception handler
    IRExceptionHandler* handler = ir_exception_handler_create(try_begin, try_end);
    IRBasicBlock* finally_block = try_stmt->finally_body
                                      ? ir_builder_create_block(builder, "finally")
                                      : nullptr;
    if (finally_block) {
        ir_exception_handler_set_finally(handler, finally_block);
    }

    // Connect current block to try_begin (forward jump), just like if/while do.
    // Without this, the current block falls through to catch_check (the next block
    // in the list), creating an infinite loop when a second try-catch follows.
    if (!ir_builder_block_has_terminator(builder)) {
        build_jump(builder, try_begin);
    }

    // Emit try begin marker
    ir_builder_set_insert_point(builder, try_begin);
    IRInstruction* try_begin_inst =
        ir_inst_create(IR_TRY_BEGIN, ir_type_create_primitive(IR_TYPE_VOID));
    ir_block_append_inst(builder->current_block, try_begin_inst);
    build_jump(builder, try_body);

    // Translate try body
    ir_builder_set_insert_point(builder, try_body);
    bool pushed_try_finally = false;
    if (try_stmt->finally_body &&
        builder->catch_finally_stack_top < IR_SCOPE_STACK_MAX) {
        builder->catch_finally_stack[builder->catch_finally_stack_top].finally_body =
            try_stmt->finally_body;
        builder->catch_finally_stack[builder->catch_finally_stack_top].handler_active = true;
        builder->catch_finally_stack_top++;
        pushed_try_finally = true;
    }
    if (!ir_builder_translate_stmt(builder, try_stmt->try_body, symbols)) {
        if (pushed_try_finally) builder->catch_finally_stack_top--;
        return false;
    }
    if (pushed_try_finally) builder->catch_finally_stack_top--;

    // Emit try end marker if block not terminated
    if (!ir_builder_block_has_terminator(builder)) {
        IRInstruction* try_end_inst =
            ir_inst_create(IR_TRY_END, ir_type_create_primitive(IR_TYPE_VOID));
        ir_block_append_inst(builder->current_block, try_end_inst);
        build_jump(builder, try_end);
    }

    // Process catch clauses. One landing pad captures the exception value for
    // the whole catch chain; later typed clauses must inspect that same value
    // instead of consuming the VM exception state a second time.
    IRValue* landingpad_value = nullptr;
    IRBasicBlock* unmatched_catch = nullptr;
    IRBasicBlock* pending_catch_next = nullptr;
    for (size_t i = 0; i < try_stmt->catch_count; i++) {
        ASTCatchClause const* clause = &try_stmt->catch_clauses[i];

        // Create catch blocks
        IRBasicBlock* catch_check = ir_builder_create_block(builder, "catch.check");
        IRBasicBlock* catch_body = ir_builder_create_block(builder, "catch.body");
        // Note: catch_end would be used for cleanup but not yet implemented

        if (pending_catch_next) {
            ir_builder_set_insert_point(builder, pending_catch_next);
            if (!ir_builder_block_has_terminator(builder)) {
                build_jump(builder, catch_check);
            }
            pending_catch_next = nullptr;
        }

        // Landing pad receives the exception
        ir_builder_set_insert_point(builder, catch_check);
        if (!landingpad_value) {
            IRInstruction* landingpad =
                ir_inst_create(IR_LANDINGPAD, ir_type_create_primitive(IR_TYPE_ANY));
            landingpad_value = ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_ANY));
            landingpad->result = landingpad_value;
            landingpad_value->reg.def = landingpad;
            ir_block_append_inst(builder->current_block, landingpad);
        }

        // Type checking for typed catches
        if (clause->type_expr || (clause->type_name && clause->type_name_length > 0)) {
            IRBasicBlock* next_catch = (i + 1 < try_stmt->catch_count)
                                           ? ir_builder_create_block(builder, "catch.next")
                                           : after_try;
            uint32_t expected_type_id = 0;
            if (expected_type_id == 0 && clause->type_name && clause->type_name_length > 0) {
                expected_type_id =
                    exception_type_id_for_name(clause->type_name, clause->type_name_length);
            }
            // Match the preserved payload at runtime. Named source types are
            // lowered before module metadata is necessarily registered, so a
            // compile-time legacy hash must be resolved by each backend using
            // the same registry as object construction.
            IRInstruction* get_payload_for_type =
                ir_inst_create(IR_ARRAY_GET, ir_type_create_primitive(IR_TYPE_ANY));
            IRValue* exception_payload_for_type =
                ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_ANY));
            get_payload_for_type->result = exception_payload_for_type;
            exception_payload_for_type->reg.def = get_payload_for_type;
            ir_inst_add_operand(get_payload_for_type, landingpad_value);
            ir_inst_add_operand(get_payload_for_type, ir_value_create_const_int(3, IR_TYPE_I64));
            ir_block_append_inst(builder->current_block, get_payload_for_type);

            auto emit_runtime_type_match = [&](uint32_t type_id) -> IRValue* {
                IRInstruction* type_test =
                    ir_inst_create(IR_TYPE_IS, ir_type_create_primitive(IR_TYPE_I1));
                IRValue* type_matches =
                    ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                type_test->result = type_matches;
                type_matches->reg.def = type_test;
                ir_inst_add_operand(type_test, exception_payload_for_type);
                ir_inst_add_operand(type_test,
                                    ir_value_create_const_int(type_id, IR_TYPE_I64));
                ir_block_append_inst(builder->current_block, type_test);
                return type_matches;
            };
            auto emit_type_match = [&](const auto& self, const ASTTypeExpr* type) -> IRValue* {
                if (!type) {
                    return ir_value_create_const_int(0, IR_TYPE_I1);
                }

                if (type->kind == AST_TYPE_UNION) {
                    IRValue* match = ir_value_create_const_int(0, IR_TYPE_I1);
                    for (size_t member_index = 0; member_index < type->as.union_type.member_count;
                         ++member_index) {
                        IRValue* member_match = self(self, type->as.union_type.members[member_index]);
                        IRInstruction* combine =
                            ir_inst_create(IR_LOG_OR, ir_type_create_primitive(IR_TYPE_I1));
                        IRValue* combined =
                            ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                        combine->result = combined;
                        combined->reg.def = combine;
                        ir_inst_add_operand(combine, match);
                        ir_inst_add_operand(combine, member_match);
                        ir_block_append_inst(builder->current_block, combine);
                        match = combined;
                    }
                    return match;
                }

                if (type->kind == AST_TYPE_NULLABLE) {
                    IRValue* inner_match = self(self, type->as.nullable.inner);
                    IRInstruction* null_compare =
                        ir_inst_create(IR_TYPE_IS, ir_type_create_primitive(IR_TYPE_I1));
                    IRValue* null_matches =
                        ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                    null_compare->result = null_matches;
                    null_matches->reg.def = null_compare;
                    ir_inst_add_operand(null_compare, exception_payload_for_type);
                    ir_inst_add_operand(null_compare,
                                        ir_value_create_const_int(VJ_THROWN_VALUE_NULL, IR_TYPE_I64));
                    ir_block_append_inst(builder->current_block, null_compare);

                    IRInstruction* combine =
                        ir_inst_create(IR_LOG_OR, ir_type_create_primitive(IR_TYPE_I1));
                    IRValue* combined =
                        ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                    combine->result = combined;
                    combined->reg.def = combine;
                    ir_inst_add_operand(combine, inner_match);
                    ir_inst_add_operand(combine, null_matches);
                    ir_block_append_inst(builder->current_block, combine);
                    return combined;
                }

                uint32_t type_id = 0;
                if (type->kind == AST_TYPE_ARRAY) {
                    type_id = VJ_THROWN_VALUE_ARRAY;
                } else if (type->kind == AST_TYPE_APPLIED) {
                    std::vector<std::string> identities;
                    ir_builder_collect_exception_type_identities(builder, type, &identities);
                    IRValue* match = ir_value_create_const_int(0, IR_TYPE_I1);
                    for (const std::string& identity : identities) {
                        uint32_t const candidate_type_id =
                            vj_user_exception_type_id(identity.c_str(), identity.size());
                        IRValue* candidate_match = emit_runtime_type_match(candidate_type_id);

                        IRInstruction* combine =
                            ir_inst_create(IR_LOG_OR, ir_type_create_primitive(IR_TYPE_I1));
                        IRValue* combined =
                            ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                        combine->result = combined;
                        combined->reg.def = combine;
                        ir_inst_add_operand(combine, match);
                        ir_inst_add_operand(combine, candidate_match);
                        ir_block_append_inst(builder->current_block, combine);
                        match = combined;
                    }
                    return match;
                } else if (type->kind == AST_TYPE_NAMED || type->kind == AST_TYPE_PRIMITIVE ||
                           type->kind == AST_TYPE_GENERIC_PARAM) {
                    type_id = exception_type_id_for_name(type->as.named.name,
                                                         type->as.named.length);
                    if (type_id == 0) {
                        char identity[512] = {0};
                        ir_builder_append_exception_type_identity(builder, type, identity,
                                                                  sizeof(identity), 0);
                        type_id = vj_user_exception_type_id(identity, strlen(identity));
                    }
                } else if (type->kind == AST_TYPE_FUNCTION) {
                    type_id = VJ_THROWN_VALUE_FUNCTION;
                } else {
                    type_id = expected_type_id;
                }

                return emit_runtime_type_match(type_id);
            };

            IRValue* type_matches =
                clause->type_expr ? emit_type_match(emit_type_match, clause->type_expr)
                                  : emit_runtime_type_match(expected_type_id);
            if (i + 1 == try_stmt->catch_count) {
                unmatched_catch = ir_builder_create_block(builder, "catch.unmatched");
                next_catch = unmatched_catch;
            }
            if (i + 1 < try_stmt->catch_count) {
                pending_catch_next = next_catch;
            }
            build_branch(builder, type_matches, catch_body, next_catch);
        } else {
            // Untyped catch - catch all exceptions
            build_jump(builder, catch_body);
        }

        // Emit catch begin marker
        ir_builder_set_insert_point(builder, catch_body);
        IRInstruction* catch_begin_inst =
            ir_inst_create(IR_CATCH_BEGIN, ir_type_create_primitive(IR_TYPE_VOID));
        ir_block_append_inst(builder->current_block, catch_begin_inst);

        // Enter catch scope for exception variable
        symbol_table_enter_scope(symbols, SCOPE_BLOCK, "catch");

            // Bind exception variable if specified
            if (clause->var_name_length > 0) {
            // Define exception variable in catch scope
            char var_name[256];
            snprintf(var_name, sizeof(var_name), "%.*s", (int)clause->var_name_length,
                     clause->var_name);

            SourceLocation const loc = {};
            Symbol* var_sym = symbol_table_define(symbols, var_name, SYMBOL_VARIABLE, 0, loc);
            if (var_sym) {
                symbol_mark_initialized(var_sym);
                // An untyped catch must preserve the original thrown payload.
                // Defaulting it to string silently discarded structured object
                // errors and made VM/native exception transport diverge. A
                // string throw still arrives as a string through the any value.
                IRType* binding_type = ir_type_create_primitive(IR_TYPE_ANY);
                if (clause->type_expr ||
                    (clause->type_name && clause->type_name_length > 0)) {
                    IRType* declared_ir_type = clause->type_expr
                                                    ? ir_builder_resolve_type_expr(builder,
                                                                                   clause->type_expr)
                                                    : nullptr;
                    Type* declared_type = nullptr;
                    if (!declared_ir_type && clause->type_name) {
                        declared_type = ir_builder_resolve_semantic_type_name(
                            builder, symbols, clause->type_name, clause->type_name_length);
                    }
                    Type* resolved_declared_type = type_resolve(declared_type);
                    const bool resolved_declared_struct =
                        resolved_declared_type &&
                        vj::TypeView(resolved_declared_type).kind() == vj::TypeKindEnum::Struct;
                    if ((vj::IRTypeView{declared_ir_type}.is_struct()) ||
                        resolved_declared_struct) {
                        if (vj::IRTypeView{declared_ir_type}.is_struct()) {
                            binding_type = declared_ir_type;
                        } else {
                        binding_type = ir_builder_ast_type_to_ir(builder, resolved_declared_type);
                        }
                    } else if (clause->type_expr &&
                               clause->type_expr->kind == AST_TYPE_ARRAY) {
                        binding_type = ir_type_create_array(
                            ir_type_create_primitive(IR_TYPE_ANY), 0);
                    } else if (clause->type_expr &&
                               (clause->type_expr->kind == AST_TYPE_NULLABLE ||
                                clause->type_expr->kind == AST_TYPE_UNION)) {
                        binding_type = ir_type_create_primitive(IR_TYPE_ANY);
                    } else if (declared_ir_type) {
                        binding_type = declared_ir_type;
                    } else if (resolved_declared_type) {
                        binding_type = ir_builder_ast_type_to_ir(builder, resolved_declared_type);
                    }
                }
                IRInstruction* get_payload = ir_inst_create(IR_ARRAY_GET, binding_type);
                IRValue* exception_payload = ir_builder_create_temp(builder, binding_type);
                get_payload->result = exception_payload;
                exception_payload->reg.def = get_payload;
                ir_inst_add_operand(get_payload, landingpad_value);
                ir_inst_add_operand(get_payload,
                                    ir_value_create_const_int(3, IR_TYPE_I64));
                ir_block_append_inst(builder->current_block, get_payload);

                IRValue* ex_alloca = build_alloca(builder, binding_type, "ex");
                build_store(builder, exception_payload, ex_alloca);
                ir_builder_set_symbol_value(builder, var_sym, ex_alloca);
                ir_builder_set_local_var(builder, var_name, ex_alloca);
            }
        }

        // Translate catch body. Returns from this body must execute this
        // try's finally block before the function terminates.
        bool pushed_catch_finally = false;
        if (try_stmt->finally_body &&
            builder->catch_finally_stack_top < IR_SCOPE_STACK_MAX) {
            builder->catch_finally_stack[builder->catch_finally_stack_top].finally_body =
                try_stmt->finally_body;
            builder->catch_finally_stack[builder->catch_finally_stack_top].handler_active = false;
            builder->catch_finally_stack_top++;
            pushed_catch_finally = true;
        }
        if (!ir_builder_translate_stmt(builder, clause->body, symbols)) {
            if (pushed_catch_finally) builder->catch_finally_stack_top--;
            symbol_table_exit_scope(symbols);
            return false;
        }
        if (pushed_catch_finally) builder->catch_finally_stack_top--;

        // Exit catch scope
        symbol_table_exit_scope(symbols);

        // Emit catch end marker and jump to continuation
        if (!ir_builder_block_has_terminator(builder)) {
            ir_exception_handler_add_catch_body(handler, builder->current_block);
            IRInstruction* catch_end_inst =
                ir_inst_create(IR_CATCH_END, ir_type_create_primitive(IR_TYPE_VOID));
            ir_block_append_inst(builder->current_block, catch_end_inst);
            build_jump(builder, finally_block ? finally_block : after_try);
        }

        // The VM handler enters the first catch check; the remaining typed
        // clauses are reached by the IR-level match chain.
        if (i == 0) {
            ir_exception_handler_add_catch(handler, catch_check, nullptr);
        }
    }

    if (unmatched_catch) {
        ir_builder_set_insert_point(builder, unmatched_catch);
        ir_exception_handler_add_catch_body(handler, unmatched_catch);
        // An unmatched typed catch must leave the current handler before
        // rethrowing, otherwise native longjmp returns to this same frame.
        IRInstruction* catch_end =
            ir_inst_create(IR_CATCH_END, ir_type_create_primitive(IR_TYPE_VOID));
        ir_block_append_inst(builder->current_block, catch_end);

        // The landing pad is an internal exception record. Rethrowing that
        // record would make the next catch observe the wrapper as its
        // payload. Slot 3 preserves the original thrown value for both VM and
        // native exception paths.
        IRInstruction* rethrow_payload =
            ir_inst_create(IR_ARRAY_GET, ir_type_create_primitive(IR_TYPE_ANY));
        IRValue* original_exception =
            ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_ANY));
        rethrow_payload->result = original_exception;
        original_exception->reg.def = rethrow_payload;
        ir_inst_add_operand(rethrow_payload, landingpad_value);
        ir_inst_add_operand(rethrow_payload, ir_value_create_const_int(3, IR_TYPE_I64));
        ir_block_append_inst(builder->current_block, rethrow_payload);

        IRInstruction* rethrow =
            ir_inst_create(IR_THROW, ir_type_create_primitive(IR_TYPE_VOID));
        ir_inst_add_operand(rethrow, original_exception);
        ir_block_append_inst(builder->current_block, rethrow);
    }

    // Process finally block if present
    if (try_stmt->finally_body && finally_block) {
        // The normal try path lands in try_end before entering finally. Keep
        // this edge explicit so native backends do not see an unterminated
        // empty block when the try body completes normally.
        ir_builder_set_insert_point(builder, try_end);
        if (!ir_builder_block_has_terminator(builder)) {
            build_jump(builder, finally_block);
        }

        // Emit finally begin marker
        ir_builder_set_insert_point(builder, finally_block);
        IRInstruction* finally_begin =
            ir_inst_create(IR_FINALLY_BEGIN, ir_type_create_primitive(IR_TYPE_VOID));
        ir_block_append_inst(builder->current_block, finally_begin);

        // Translate finally body
        if (!ir_builder_translate_stmt(builder, try_stmt->finally_body, symbols)) {
            return false;
        }

        // Emit finally end marker
        if (!ir_builder_block_has_terminator(builder)) {
            IRInstruction* finally_end =
                ir_inst_create(IR_FINALLY_END, ir_type_create_primitive(IR_TYPE_VOID));
            ir_block_append_inst(builder->current_block, finally_end);
            build_jump(builder, after_try);
        }
    } else {
        // A try without finally still needs an explicit normal edge from the
        // shared try-end block to the continuation.
        ir_builder_set_insert_point(builder, try_end);
        if (!ir_builder_block_has_terminator(builder)) {
            build_jump(builder, after_try);
        }
    }

    // Add handler to exception table
    ir_exception_table_add_handler(builder->current_function->exception_table, handler);

    // Continue after try-catch-finally
    ir_builder_set_insert_point(builder, after_try);

    return true;
}

static bool translate_throw_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;

    // A throw exits every lexical block at or below the current block depth.
    // Run those defers before emitting the throw terminator; appending them
    // after a terminator would produce invalid native basic blocks and would
    // also leave the same defer registered for recursive execution.
    if (!execute_and_pop_unwound_defers(builder, builder->block_depth, symbols)) {
        return false;
    }
    if (ir_builder_block_has_terminator(builder)) {
        return true;
    }

    // Translate exception expression
    IRValue* exception = ir_builder_translate_expr(builder, throw_stmt->value, symbols);
    if (!exception) {
        ir_builder_set_error(builder, "Failed to translate throw expression");
        return false;
    }

    // Emit throw instruction
    IRInstruction* throw_inst = ir_inst_create(IR_THROW, ir_type_create_primitive(IR_TYPE_VOID));
    ir_inst_add_operand(throw_inst, exception);
    ir_block_append_inst(builder->current_block, throw_inst);

    // Throw is a terminator (no code after throw)
    // Note: We don't add a jump here because throw terminates the block

    return true;
}

/**
 * Execute and pop all defers for the specified block depth (LIFO order).
 * This is used when exiting a block scope.
 */
static bool execute_and_pop_block_defers(IRBuilder* builder, size_t target_depth,
                                         SymbolTable* symbols) {
    // Execute defers at this depth in reverse order (LIFO)
    for (size_t i = builder->defer_stack.size(); i-- > 0;) {
        if (builder->defer_stack[i].block_depth == target_depth) {
            if (!ir_builder_translate_stmt(builder, builder->defer_stack[i].stmt, symbols)) {
                return false;
            }
        }
    }

    // Remove defers at this depth from the stack
    size_t new_count = 0;
    for (size_t i = 0; i < builder->defer_stack.size(); i++) {
        if (builder->defer_stack[i].block_depth != target_depth) {
            builder->defer_stack[new_count] = builder->defer_stack[i];
            new_count++;
        }
    }
    builder->defer_stack.resize(new_count);

    return true;
}

static bool execute_and_pop_unwound_defers(IRBuilder* builder, size_t minimum_depth,
                                           SymbolTable* symbols) {
    size_t const saved_count = builder->defer_stack.size();
    size_t unwind_count = 0;
    for (size_t i = 0; i < saved_count; ++i) {
        if (builder->defer_stack[i].block_depth >= minimum_depth) {
            unwind_count++;
        }
    }
    if (unwind_count == 0) {
        return true;
    }

    std::vector<IRBuilder::DeferEntry> saved_defer_stack = builder->defer_stack;

    size_t retained_count = 0;
    for (size_t i = 0; i < saved_count; ++i) {
        if (saved_defer_stack[i].block_depth < minimum_depth) {
            builder->defer_stack[retained_count++] = saved_defer_stack[i];
        }
    }
    builder->defer_stack.resize(retained_count);

    bool success = true;
    for (size_t i = saved_count; i > 0; --i) {
        if (saved_defer_stack[i - 1].block_depth < minimum_depth) {
            continue;
        }
        if (!ir_builder_translate_stmt(builder, saved_defer_stack[i - 1].stmt, symbols)) {
            success = false;
            break;
        }
        if (ir_builder_block_has_terminator(builder)) {
            break;
        }
    }
    // The unwound entries have already executed and must stay removed. Restoring
    // the saved stack here would execute a finally/defer body a second time when
    // an outer scope is lowered, which changes observable control-flow state.
    builder->defer_stack.resize(retained_count);
    return success;
}

static bool translate_defer_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    (void)symbols;  // Not needed for now

    // Add defer statement to the defer stack
    builder->defer_stack.push_back({stmt->as.defer_stmt.stmt, builder->block_depth});
    return true;
}

// ============================================================================
// Runtime-checked casts (VLDD-001)
// ============================================================================

static uint32_t ir_builder_runtime_type_id_for_semantic(Type* type) {
    Type const* resolved = type_resolve(type);
    if (!resolved) {
        return 0;
    }
    switch (resolved->kind) {
        case TYPE_STRING:
            return VJ_THROWN_VALUE_STRING;
        case TYPE_INT:
            return VJ_THROWN_VALUE_INT;
        case TYPE_FLOAT:
            return VJ_THROWN_VALUE_FLOAT;
        case TYPE_BOOL:
            return VJ_THROWN_VALUE_BOOL;
        case TYPE_ARRAY:
            return VJ_THROWN_VALUE_ARRAY;
        case TYPE_NULL:
            return VJ_THROWN_VALUE_NULL;
        case TYPE_OBJECT:
            return VJ_THROWN_VALUE_OBJECT;
        case TYPE_FUNCTION:
            return VJ_THROWN_VALUE_FUNCTION;
        case TYPE_INTERFACE:
            // Interface values use a disjoint runtime identity space so
            // interface ids cannot collide with primitive/struct ids.
            return 0x20000000U | type_interface_id(resolved);
        case TYPE_STRUCT: {
            // Same identity space as typed-catch / native object_new_typed.
            // Generic instances must include their applied arguments. The
            // native object creator hashes the canonical IR name (for example
            // `Holder<int?>`), while hashing only the declaration name would
            // collapse every instantiation to `Holder`.
            char identity[512] = {0};
            size_t const identity_length =
                ir_builder_append_type_identity(const_cast<Type*>(resolved), identity,
                                                sizeof(identity), 0);
            if (identity_length > 0) {
                return vj_user_exception_type_id(identity, identity_length);
            }
            return 0;
        }
        default:
            return 0;
    }
}

static void ir_builder_emit_throw_message(IRBuilder* builder, const char* message) {
    if (!builder || !message || ir_builder_block_has_terminator(builder)) {
        return;
    }
    IRValue* msg = ir_builder_get_or_create_string(builder, message, strlen(message));
    IRInstruction* throw_inst =
        ir_inst_create(IR_THROW, ir_type_create_primitive(IR_TYPE_VOID));
    ir_inst_add_operand(throw_inst, msg);
    ir_block_append_inst(builder->current_block, throw_inst);
}

static void ir_builder_emit_type_check_or_throw(IRBuilder* builder, IRValue* value,
                                                uint32_t type_id, const char* fail_message) {
    if (!builder || !value || type_id == 0 || !fail_message) {
        return;
    }
    if (ir_builder_block_has_terminator(builder)) {
        return;
    }

    IRInstruction* is_inst =
        ir_inst_create(IR_TYPE_IS, ir_type_create_primitive(IR_TYPE_I1));
    IRValue* is_type = ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
    is_inst->result = is_type;
    is_type->reg.def = is_inst;
    ir_inst_add_operand(is_inst, value);
    ir_inst_add_operand(is_inst, ir_value_create_const_int((int64_t)type_id, IR_TYPE_I64));
    ir_block_append_inst(builder->current_block, is_inst);

    IRBasicBlock* ok_block = ir_builder_create_block(builder, "cast.ok");
    IRBasicBlock* fail_block = ir_builder_create_block(builder, "cast.fail");
    build_branch(builder, is_type, ok_block, fail_block);

    ir_builder_set_insert_point(builder, fail_block);
    ir_builder_emit_throw_message(builder, fail_message);

    ir_builder_set_insert_point(builder, ok_block);
}

static void ir_builder_emit_nullable_interface_cast_check(IRBuilder* builder, IRValue* value,
                                                          uint32_t interface_type_id,
                                                          const char* fail_message) {
    if (!builder || !value || interface_type_id == 0 || !fail_message ||
        ir_builder_block_has_terminator(builder)) {
        return;
    }

    auto emit_type_test = [&](uint32_t type_id) -> IRValue* {
        IRInstruction* test = ir_inst_create(IR_TYPE_IS, ir_type_create_primitive(IR_TYPE_I1));
        IRValue* result = ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
        if (!test || !result) {
            return nullptr;
        }
        test->result = result;
        result->reg.def = test;
        ir_inst_add_operand(test, value);
        ir_inst_add_operand(test, ir_value_create_const_int((int64_t)type_id, IR_TYPE_I64));
        ir_block_append_inst(builder->current_block, test);
        return result;
    };

    IRValue* is_interface = emit_type_test(interface_type_id);
    IRValue* is_null = emit_type_test(VJ_THROWN_VALUE_NULL);
    if (!is_interface || !is_null) {
        return;
    }
    IRValue* accepted = build_binop(builder, IR_OR, is_interface, is_null);
    if (!accepted) {
        return;
    }

    IRBasicBlock* ok_block = ir_builder_create_block(builder, "nullable.cast.ok");
    IRBasicBlock* fail_block = ir_builder_create_block(builder, "nullable.cast.fail");
    build_branch(builder, accepted, ok_block, fail_block);
    ir_builder_set_insert_point(builder, fail_block);
    ir_builder_emit_throw_message(builder, fail_message);
    ir_builder_set_insert_point(builder, ok_block);
}

static void ir_builder_emit_array_element_cast_checks(IRBuilder* builder, IRValue* array_value,
                                                      uint32_t element_type_id,
                                                      const char* fail_message) {
    if (!builder || !array_value || element_type_id == 0 || !fail_message) {
        return;
    }
    if (ir_builder_block_has_terminator(builder)) {
        return;
    }

    IRType* i64 = ir_type_create_primitive(IR_TYPE_I64);
    IRType* any_ty = ir_type_create_primitive(IR_TYPE_ANY);

    IRInstruction* len_inst = ir_inst_create(IR_ARRAY_LEN, i64);
    IRValue* length = ir_builder_create_temp(builder, i64);
    len_inst->result = length;
    length->reg.def = len_inst;
    ir_inst_add_operand(len_inst, array_value);
    ir_block_append_inst(builder->current_block, len_inst);

    IRValue* index_slot = build_alloca(builder, i64, "cast.arr.i");
    build_store(builder, ir_value_create_const_int(0, IR_TYPE_I64), index_slot);

    IRBasicBlock* cond_block = ir_builder_create_block(builder, "cast.arr.cond");
    IRBasicBlock* body_block = ir_builder_create_block(builder, "cast.arr.body");
    IRBasicBlock* step_block = ir_builder_create_block(builder, "cast.arr.step");
    IRBasicBlock* done_block = ir_builder_create_block(builder, "cast.arr.done");
    build_jump(builder, cond_block);

    ir_builder_set_insert_point(builder, cond_block);
    IRValue* index = build_load(builder, index_slot);
    IRValue* in_range = build_cmp(builder, IR_CMP_LT, index, length);
    build_branch(builder, in_range, body_block, done_block);

    ir_builder_set_insert_point(builder, body_block);
    IRInstruction* get_inst = ir_inst_create(IR_ARRAY_GET, any_ty);
    IRValue* element = ir_builder_create_temp(builder, any_ty);
    get_inst->result = element;
    element->reg.def = get_inst;
    ir_inst_add_operand(get_inst, array_value);
    ir_inst_add_operand(get_inst, index);
    ir_block_append_inst(builder->current_block, get_inst);
    ir_builder_emit_type_check_or_throw(builder, element, element_type_id, fail_message);
    if (!ir_builder_block_has_terminator(builder)) {
        build_jump(builder, step_block);
    }

    ir_builder_set_insert_point(builder, step_block);
    IRValue* next = build_binop(builder, IR_ADD, index,
                                ir_value_create_const_int(1, IR_TYPE_I64));
    build_store(builder, next, index_slot);
    build_jump(builder, cond_block);

    ir_builder_set_insert_point(builder, done_block);
}

static bool ir_builder_ast_type_name_eq(const ASTTypeExpr* type_expr, const char* name) {
    if (!type_expr || !name || !type_expr->as.named.name) {
        return false;
    }
    if (type_expr->kind != AST_TYPE_NAMED && type_expr->kind != AST_TYPE_PRIMITIVE &&
        type_expr->kind != AST_TYPE_GENERIC_PARAM) {
        return false;
    }
    size_t const len = strlen(name);
    return type_expr->as.named.length == len &&
           strncmp(type_expr->as.named.name, name, len) == 0;
}

static uint32_t ir_builder_runtime_type_id_for_ast_type(const ASTTypeExpr* type_expr) {
    if (!type_expr) {
        return 0;
    }
    if (type_expr->kind == AST_TYPE_ARRAY) {
        return VJ_THROWN_VALUE_ARRAY;
    }
    if (ir_builder_ast_type_name_eq(type_expr, "string")) {
        return VJ_THROWN_VALUE_STRING;
    }
    if (ir_builder_ast_type_name_eq(type_expr, "int")) {
        return VJ_THROWN_VALUE_INT;
    }
    if (ir_builder_ast_type_name_eq(type_expr, "float")) {
        return VJ_THROWN_VALUE_FLOAT;
    }
    if (ir_builder_ast_type_name_eq(type_expr, "bool")) {
        return VJ_THROWN_VALUE_BOOL;
    }
    if (ir_builder_ast_type_name_eq(type_expr, "object")) {
        return VJ_THROWN_VALUE_OBJECT;
    }
    if (ir_builder_ast_type_name_eq(type_expr, "null")) {
        return VJ_THROWN_VALUE_NULL;
    }
    return 0;
}

// After a successful primitive `as T` type-check, emit IR_CAST so native
// consumers see unboxed T bits. Returning the original any-tagged payload
// makes `total + (pair[1] as int)` add NaN-box tags on native while VM
// arithmetic happens to tolerate boxed ints.
static IRValue* ir_builder_emit_primitive_unbox_cast(IRBuilder* builder, IRValue* value,
                                                     IRType* dest_type) {
    if (!builder || !value || !dest_type) {
        return value;
    }
    auto const dest_type_view = vj::IRTypeView{dest_type};
    auto const dest_kind = dest_type_view.kind();
    if (!vj::ir_typekind_is_integer(dest_kind) && !vj::ir_typekind_is_float(dest_kind) &&
        dest_kind != vj::IRTypeKindEnum::String) {
        return value;
    }
    auto const value_type_view = vj::IRValueView{value}.type();
    if (value_type_view && value_type_view.kind() == dest_kind &&
        value_type_view.kind() != vj::IRTypeKindEnum::Any) {
        return value;
    }
    IRInstruction* cast = ir_inst_create(IR_CAST, dest_type);
    if (!cast) {
        return value;
    }
    ir_inst_add_operand(cast, value);
    IRValue* result = ir_builder_create_temp(builder, dest_type);
    if (!result) {
        return value;
    }
    cast->result = result;
    result->reg.def = cast;
    ir_block_append_inst(builder->current_block, cast);
    return result;
}

static IRType* ir_builder_primitive_ir_type_for_cast(IRBuilder* builder,
                                                     const ASTTypeExpr* target_ast,
                                                     Type* target_type) {
    if (target_ast) {
        if (ir_builder_ast_type_name_eq(target_ast, "int")) {
            return ir_type_create_primitive(IR_TYPE_I64);
        }
        if (ir_builder_ast_type_name_eq(target_ast, "float")) {
            return ir_type_create_primitive(IR_TYPE_F64);
        }
        if (ir_builder_ast_type_name_eq(target_ast, "bool")) {
            return ir_type_create_primitive(IR_TYPE_I1);
        }
        if (ir_builder_ast_type_name_eq(target_ast, "string")) {
            return ir_type_create_primitive(IR_TYPE_STRING);
        }
    }
    if (target_type) {
        Type const* resolved = type_resolve(target_type);
        if (resolved) {
            switch (resolved->kind) {
                case TYPE_INT:
                    return ir_type_create_primitive(IR_TYPE_I64);
                case TYPE_FLOAT:
                    return ir_type_create_primitive(IR_TYPE_F64);
                case TYPE_BOOL:
                    return ir_type_create_primitive(IR_TYPE_I1);
                case TYPE_STRING:
                    return ir_type_create_primitive(IR_TYPE_STRING);
                default:
                    break;
            }
        }
        return ir_builder_ast_type_to_ir(builder, target_type);
    }
    return nullptr;
}

static const char* ir_builder_cast_fail_message_for_ast(const ASTTypeExpr* type_expr) {
    if (!type_expr) {
        return "cast failed: expected value";
    }
    if (type_expr->kind == AST_TYPE_ARRAY) {
        const ASTTypeExpr* element = type_expr->as.array.element_type;
        if (ir_builder_ast_type_name_eq(element, "object")) {
            return "cast failed: expected [object]";
        }
        if (ir_builder_ast_type_name_eq(element, "int")) {
            return "cast failed: expected [int]";
        }
        if (ir_builder_ast_type_name_eq(element, "string")) {
            return "cast failed: expected [string]";
        }
        if (ir_builder_ast_type_name_eq(element, "bool")) {
            return "cast failed: expected [bool]";
        }
        return "cast failed: expected array";
    }
    if (ir_builder_ast_type_name_eq(type_expr, "object")) {
        return "cast failed: expected object";
    }
    if (ir_builder_ast_type_name_eq(type_expr, "int")) {
        return "cast failed: expected int";
    }
    if (ir_builder_ast_type_name_eq(type_expr, "string")) {
        return "cast failed: expected string";
    }
    if (ir_builder_ast_type_name_eq(type_expr, "bool")) {
        return "cast failed: expected bool";
    }
    if (ir_builder_ast_type_name_eq(type_expr, "float")) {
        return "cast failed: expected float";
    }
    if (ir_builder_ast_type_name_eq(type_expr, "null")) {
        return "cast failed: expected null";
    }
    if ((type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE ||
         type_expr->kind == AST_TYPE_GENERIC_PARAM) &&
        type_expr->as.named.name && type_expr->as.named.length > 0) {
        // Named user types that are not builtins — prefer struct wording;
        // interface casts override this path with a dedicated message.
        return "cast failed: expected struct value";
    }
    return "cast failed: expected value";
}

static Type* ir_builder_resolve_struct_field_type(IRBuilder* builder, Type* struct_type,
                                                  Type* field_type) {
    Type* resolved = type_resolve(field_type);
    if (!builder || !struct_type ||
        vj::TypeView(struct_type).kind() != vj::TypeKindEnum::Struct || !resolved) {
        return resolved;
    }
    const auto struct_view = vj::TypeView(struct_type);
    const auto type_params = struct_view.struct_type_parameters();
    const auto applied_args = struct_view.struct_applied_arguments();
    const char* resolved_var_name = vj::TypeView(resolved).var_name();
    if (resolved_var_name && !type_params.empty() && !applied_args.empty()) {
        size_t const name_len = strlen(resolved_var_name);
        for (size_t i = 0; i < type_params.size(); ++i) {
            const TypeParam& param = type_params[i];
            if (!param.name || param.name_length != name_len ||
                strncmp(param.name, resolved_var_name, name_len) != 0) {
                continue;
            }
            if (i < applied_args.size() && applied_args[i]) {
                return type_resolve(const_cast<Type*>(applied_args[i]));
            }
            break;
        }
    }
    if (builder->semantic_type_context && !type_params.empty() && !applied_args.empty()) {
        size_t const count = type_params.size();
        const char* names[32];
        size_t lengths[32];
        Type* args[32];
        if (count <= 32) {
            for (size_t i = 0; i < count; ++i) {
                names[i] = type_params[i].name;
                lengths[i] = type_params[i].name_length;
                args[i] = i < applied_args.size()
                              ? const_cast<Type*>(applied_args[i])
                              : type_params[i].default_type;
            }
            TypeSubstitution const* substitution = type_substitution_create(
                builder->semantic_type_context, names, lengths, args, count);
            if (substitution) {
                Type* substituted =
                    type_substitute(builder->semantic_type_context, field_type, substitution);
                if (substituted) {
                    return type_resolve(substituted);
                }
            }
        }
    }
    return resolved;
}

// Runtime-checked object/JSON → tagged struct materialization. Nested struct
// fields recurse so `object as Outer` materializes `inner: Inner` bags too.
// Nullable targets (`Leaf?`, `Inner?`) use the non-null struct IR shape for
// materialization and accept null without throwing.
static IRValue* ir_builder_cast_value_to_struct(IRBuilder* builder, SymbolTable* symbols,
                                                IRValue* value, Type* target_type) {
    if (!builder || !symbols || !value || !target_type ||
        vj::TypeView(target_type).kind() != vj::TypeKindEnum::Struct) {
        return value;
    }

    // `ir_builder_ast_type_to_ir` collapses nullable structs to ANY. Peel the
    // flag on the shared Type* only for the materialize lookup — never copy the
    // Type onto the stack, because the IR metadata cache keys by Type*.
    bool const nullable_target = type_is_nullable(target_type);
    uint32_t const saved_flags = target_type->flags;
    target_type->flags &= ~TYPE_FLAG_NULLABLE;
    uint32_t ast_type_id = ir_builder_runtime_type_id_for_semantic(target_type);
    // The VM HTTP owner frame is the runtime representation of the public
    // Request/Response aggregates.  These two aggregates may arrive through
    // an imported alias whose semantic identity is a module-local runtime id;
    // use the stable public name identity at this boundary so `as Request`
    // and `as Response` accept the borrowed frame without materializing it.
    const std::string_view target_name = vj::TypeView(target_type).name();
    if (target_name == "Request" || target_name == "Response") {
        ast_type_id = vj_user_exception_type_id(target_name.data(), target_name.size());
    }
    IRType* ir_struct_type = ir_builder_ast_type_to_ir(builder, target_type);
    target_type->flags = saved_flags;
    if (!vj::IRTypeView{ir_struct_type}.is_struct() || ast_type_id == 0) {
        ir_builder_emit_type_check_or_throw(builder, value, ast_type_id,
                                            "cast failed: expected struct value");
        return value;
    }

    const Symbol* getter = symbol_table_lookup(symbols, "_json_object_get_value");
    if (!getter || getter->kind != SYMBOL_FUNCTION) {
        ir_builder_emit_type_check_or_throw(builder, value, ast_type_id,
                                            "cast failed: expected struct value");
        return value;
    }
    IRValue* getter_fn = ir_builder_make_function_ref_from_symbol(
        builder, symbols, getter, nullptr, "_json_object_get_value");
    if (!getter_fn) {
        ir_builder_emit_type_check_or_throw(builder, value, ast_type_id,
                                            "cast failed: expected struct value");
        return value;
    }

    IRType* any_ty = ir_type_create_primitive(IR_TYPE_ANY);
    IRType* i1_ty = ir_type_create_primitive(IR_TYPE_I1);
    IRValue* result_slot = build_alloca(builder, any_ty, "cast.struct.result");

    IRInstruction* is_struct_inst = ir_inst_create(IR_TYPE_IS, i1_ty);
    IRValue* is_struct = ir_builder_create_temp(builder, i1_ty);
    is_struct_inst->result = is_struct;
    is_struct->reg.def = is_struct_inst;
    ir_inst_add_operand(is_struct_inst, value);
    ir_inst_add_operand(is_struct_inst,
                        ir_value_create_const_int((int64_t)ast_type_id, IR_TYPE_I64));
    ir_block_append_inst(builder->current_block, is_struct_inst);

    IRBasicBlock* passthrough_block = ir_builder_create_block(builder, "cast.struct.ok");
    IRBasicBlock* after_struct_block =
        ir_builder_create_block(builder, "cast.struct.after_struct");
    IRBasicBlock* object_check_block = ir_builder_create_block(builder, "cast.struct.object");
    IRBasicBlock* materialize_block =
        ir_builder_create_block(builder, "cast.struct.materialize");
    IRBasicBlock* fail_block = ir_builder_create_block(builder, "cast.struct.fail");
    IRBasicBlock* done_block = ir_builder_create_block(builder, "cast.struct.done");
    build_branch(builder, is_struct, passthrough_block, after_struct_block);

    ir_builder_set_insert_point(builder, passthrough_block);
    build_store(builder, value, result_slot);
    build_jump(builder, done_block);

    ir_builder_set_insert_point(builder, after_struct_block);
    if (nullable_target) {
        IRInstruction* is_null_inst = ir_inst_create(IR_TYPE_IS, i1_ty);
        IRValue* is_null = ir_builder_create_temp(builder, i1_ty);
        is_null_inst->result = is_null;
        is_null->reg.def = is_null_inst;
        ir_inst_add_operand(is_null_inst, value);
        ir_inst_add_operand(is_null_inst, ir_value_create_const_int(
                                               (int64_t)VJ_THROWN_VALUE_NULL, IR_TYPE_I64));
        ir_block_append_inst(builder->current_block, is_null_inst);

        IRBasicBlock* null_ok_block = ir_builder_create_block(builder, "cast.struct.null_ok");
        build_branch(builder, is_null, null_ok_block, object_check_block);

        ir_builder_set_insert_point(builder, null_ok_block);
        build_store(builder, value, result_slot);
        build_jump(builder, done_block);
    } else {
        build_jump(builder, object_check_block);
    }

    ir_builder_set_insert_point(builder, object_check_block);
    IRInstruction* is_object_inst = ir_inst_create(IR_TYPE_IS, i1_ty);
    IRValue* is_object = ir_builder_create_temp(builder, i1_ty);
    is_object_inst->result = is_object;
    is_object->reg.def = is_object_inst;
    ir_inst_add_operand(is_object_inst, value);
    ir_inst_add_operand(is_object_inst, ir_value_create_const_int(
                                             (int64_t)VJ_THROWN_VALUE_OBJECT, IR_TYPE_I64));
    ir_block_append_inst(builder->current_block, is_object_inst);
    build_branch(builder, is_object, materialize_block, fail_block);

    ir_builder_set_insert_point(builder, fail_block);
    ir_builder_emit_throw_message(builder, "cast failed: expected struct value");

    ir_builder_set_insert_point(builder, materialize_block);
    IRInstruction* new_inst = ir_inst_create(IR_STRUCT_NEW, ir_struct_type);
    IRValue* struct_val = ir_builder_create_temp(builder, ir_struct_type);
    new_inst->result = struct_val;
    struct_val->reg.def = new_inst;
    ir_block_append_inst(builder->current_block, new_inst);

    auto const struct_field_names = vj::IRTypeView{ir_struct_type}.struct_field_names();
    for (size_t i = 0; i < struct_field_names.size(); i++) {
        const char* field_name = struct_field_names[i];
        if (!field_name) {
            continue;
        }
        IRValue* key =
            ir_builder_get_or_create_string(builder, field_name, strlen(field_name));
        IRValue* get_args[2] = {value, key};
        IRValue* field_value = build_call(builder, getter_fn, get_args, 2, false);
        if (!field_value) {
            return nullptr;
        }

        const TypeField* semantic_field =
            type_struct_find_field(target_type, field_name, strlen(field_name));
        if (semantic_field && semantic_field->type) {
            Type* field_ty =
                ir_builder_resolve_struct_field_type(builder, target_type, semantic_field->type);
            if (field_ty && vj::TypeView(field_ty).kind() == vj::TypeKindEnum::Struct) {
                field_value =
                    ir_builder_cast_value_to_struct(builder, symbols, field_value, field_ty);
                if (!field_value) {
                    return nullptr;
                }
            }
        }

        IRInstruction* set_inst =
            ir_inst_create(IR_STRUCT_SET, ir_type_create_primitive(IR_TYPE_VOID));
        ir_inst_add_operand(set_inst, struct_val);
        ir_inst_add_operand(set_inst, ir_value_create_const_int((int64_t)i, IR_TYPE_I64));
        ir_inst_add_operand(set_inst, field_value);
        ir_block_append_inst(builder->current_block, set_inst);
    }
    build_store(builder, struct_val, result_slot);
    build_jump(builder, done_block);

    ir_builder_set_insert_point(builder, done_block);
    return build_load(builder, result_slot);
}

static IRValue* translate_cast_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    if (!builder || !expr || expr->type != EXPR_CAST || !expr->as.cast.operand) {
        return nullptr;
    }

    IRValue* value = ir_builder_translate_expr(builder, expr->as.cast.operand, symbols);
    if (!value) {
        return nullptr;
    }

    Type* target_type = nullptr;
    if (expr->inferred_type) {
        target_type = type_resolve(expr->inferred_type);
    }
    if (!target_type && expr->as.cast.target_type) {
        target_type =
            ir_builder_resolve_semantic_type_expr(builder, symbols, expr->as.cast.target_type);
        target_type = type_resolve(target_type);
    }

    // Prefer AST surface for builtin / array cast targets. Builtin names like
    // `int` are not always present as symbol-table type entries during IR.
    const ASTTypeExpr* target_ast = expr->as.cast.target_type;
    uint32_t ast_type_id = 0;
    // Applied user types must use the semantic/IR identity.  The AST spelling
    // can encode generic arguments differently across an imported module
    // boundary, while struct instances are tagged from their canonical IR name.
    // Keep the AST identity for primitive/array casts where it is the stable
    // runtime contract.
    if (target_type &&
        (vj::TypeView(target_type).kind() == vj::TypeKindEnum::Struct ||
         vj::TypeView(target_type).kind() == vj::TypeKindEnum::Interface)) {
        ast_type_id = ir_builder_runtime_type_id_for_semantic(target_type);
    }
    if (ast_type_id == 0) {
        ast_type_id = ir_builder_runtime_type_id_for_ast_type(target_ast);
    }
    if (ast_type_id == 0) {
        ast_type_id = ir_builder_runtime_type_id_for_semantic(target_type);
    }
    if (ast_type_id == 0) {
        // No stable runtime identity for this target yet.
        return value;
    }

    // Always validate checkable targets. A compile-time "same kind" shortcut is
    // unsafe while identifier semantic types can still refine past an explicit
    // `any` annotation (for example `let a: any = [{...}]; a as [object]`).
    // IR_TYPE_IS on an already-correct payload is cheap and keeps the cast
    // contract honest.

    if (target_ast && target_ast->kind == AST_TYPE_ARRAY) {
        ir_builder_emit_type_check_or_throw(builder, value, VJ_THROWN_VALUE_ARRAY,
                                            "cast failed: expected array");
        uint32_t element_id =
            ir_builder_runtime_type_id_for_ast_type(target_ast->as.array.element_type);
        if (element_id == 0 && target_type &&
            vj::TypeView(target_type).kind() == vj::TypeKindEnum::Array) {
            element_id = ir_builder_runtime_type_id_for_semantic(type_array_element(target_type));
        }
        if (element_id != 0 && element_id != VJ_THROWN_VALUE_ARRAY) {
            ir_builder_emit_array_element_cast_checks(
                builder, value, element_id, ir_builder_cast_fail_message_for_ast(target_ast));
        }
        return value;
    }

    if (target_type && vj::TypeView(target_type).kind() == vj::TypeKindEnum::Array) {
        Type* element = type_resolve(type_array_element(target_type));
        uint32_t const element_id = ir_builder_runtime_type_id_for_semantic(element);
        ir_builder_emit_type_check_or_throw(builder, value, VJ_THROWN_VALUE_ARRAY,
                                            "cast failed: expected array");
        if (element_id != 0 && element &&
            vj::TypeView(element).kind() != vj::TypeKindEnum::Any &&
            vj::TypeView(element).kind() != vj::TypeKindEnum::Unknown) {
            ir_builder_emit_array_element_cast_checks(
                builder, value, element_id, "cast failed: expected array element type");
        }
        return value;
    }

    if (target_type && vj::TypeView(target_type).kind() == vj::TypeKindEnum::Interface) {
        if (type_is_nullable(target_type)) {
            ir_builder_emit_nullable_interface_cast_check(
                builder, value, ast_type_id, "cast failed: expected interface value");
        } else {
            ir_builder_emit_type_check_or_throw(builder, value, ast_type_id,
                                                "cast failed: expected interface value");
        }
        return value;
    }

    if (target_type && vj::TypeView(target_type).kind() == vj::TypeKindEnum::Struct) {
        // Already-tagged struct instances keep the cheap TYPE_IS path. Open
        // object / JSON bags materialize a typed struct by field name so
        // `object as Leaf` matches the hard-any / VLDD narrowing contract.
        // Nested struct fields recurse through the same materializer.
        return ir_builder_cast_value_to_struct(builder, symbols, value, target_type);
    }

    // User-struct / typed-catch identities always set the 0x80000000 bit.
    // Check this before the interface-bit heuristic: FNV hashes used for
    // structs can also set 0x20000000 in the lower bits.
    if ((ast_type_id & 0x80000000U) == 0x80000000U) {
        ir_builder_emit_type_check_or_throw(builder, value, ast_type_id,
                                            "cast failed: expected struct value");
        return value;
    }

    // Interface identities use 0x20000000|id and never set 0x80000000.
    if ((ast_type_id & 0x20000000U) == 0x20000000U) {
        ir_builder_emit_type_check_or_throw(builder, value, ast_type_id,
                                            "cast failed: expected interface value");
        return value;
    }

    ir_builder_emit_type_check_or_throw(builder, value, ast_type_id,
                                        ir_builder_cast_fail_message_for_ast(target_ast));
    IRType* dest_ir =
        ir_builder_primitive_ir_type_for_cast(builder, target_ast, target_type);
    return ir_builder_emit_primitive_unbox_cast(builder, value, dest_ir);
}

// ============================================================================
// Expression Translation
// ============================================================================

static IRValue* ir_builder_make_unit_variant(IRBuilder* builder, const Symbol* variant_sym) {
    if (!builder || !variant_sym || !variant_sym->type) return nullptr;
    IRType* result_type = ir_builder_ast_type_to_ir(builder, variant_sym->type);
    if (!result_type) return nullptr;
    IRInstruction* variant_inst = ir_inst_create(IR_VARIANT_NEW, result_type);
    IRValue* result = ir_builder_create_temp(builder, result_type);
    if (!variant_inst || !result) return nullptr;
    variant_inst->result = result;
    result->reg.def = variant_inst;
    ir_inst_add_operand(
        variant_inst,
        ir_value_create_const_int((int64_t)variant_sym->enum_discriminant, IR_TYPE_I64));
    ir_block_append_inst(builder->current_block, variant_inst);
    return result;
}

IRValue* ir_builder_translate_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    if (!builder || !expr) {
        return nullptr;
    }
    IRNodeProfileScope node_profile(ir_function_profile_state.expressions[static_cast<unsigned char>(expr->type)]);

    const char* debug_file =
        (builder->module && builder->module->name) ? builder->module->name : nullptr;
    ir_set_current_debug_loc(debug_file, (uint32_t)expr->location.line,
                             (uint32_t)expr->location.column);

    switch (expr->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
            return translate_literal_expr(builder, expr);

        case EXPR_IDENTIFIER:
            return translate_identifier_expr(builder, expr, symbols);

        case EXPR_BINARY:
            return translate_binary_expr(builder, expr, symbols);

        case EXPR_UNARY:
            return translate_unary_expr(builder, expr, symbols);

        case EXPR_CALL:
            return translate_call_expr(builder, expr, symbols);

        case EXPR_INDEX:
            return translate_index_expr(builder, expr, symbols);

        case EXPR_ARRAY:
        case EXPR_TUPLE:
            return translate_array_literal(builder, expr, symbols);

        case EXPR_STRUCT:
            return translate_struct_literal(builder, expr, symbols);

        case EXPR_OBJECT:
            return translate_object_literal(builder, expr, symbols);

        case EXPR_MEMBER:
            return translate_member_expr(builder, expr, symbols);

        case EXPR_SCOPE_ACCESS:
            return translate_scope_access_expr(builder, expr, symbols);

        case EXPR_ASSIGNMENT:
            return translate_assignment_expr(builder, expr, symbols);

        case EXPR_DESTRUCT_ASSIGN:
            return translate_destruct_assignment_expr(builder, expr, symbols);

        case EXPR_GROUPING:
            return ir_builder_translate_expr(builder, expr->as.grouping.expr, symbols);

        case EXPR_CAST:
            // VLDD-001: dynamic sources emit IR_TYPE_IS + throw on mismatch.
            // Proven identity casts remain a no-op at runtime.
            return translate_cast_expr(builder, expr, symbols);

        case EXPR_TERNARY:
            return translate_ternary_expr(builder, expr, symbols);

        case EXPR_MATCH:
            return translate_match_expr(builder, expr, symbols);

        case EXPR_LAMBDA:
            return translate_lambda_expr(builder, expr, symbols);

        case EXPR_INTERPOLATED: {
            // Forward declaration handled below
            extern IRValue* translate_interpolated_string_expr(IRBuilder * builder, ASTExpr * expr,
                                                               SymbolTable * symbols);
            return translate_interpolated_string_expr(builder, expr, symbols);
        }

        case EXPR_COMPTIME: {
            if (expr->as.comptime.is_block || !expr->as.comptime.expr) {
                ir_builder_set_error(
                    builder, "Unmaterialized comptime block reached runtime IR generation");
                return nullptr;
            }
            Arena* arena = ir_builder_comptime_arena(builder);
            if (!arena) {
                ir_builder_set_error(builder, "Comptime materialization has no owning module arena");
                return nullptr;
            }
            ComptimeContext context = comptime_context_init(arena);
            comptime_context_set_program(&context, builder->current_program);
            comptime_context_set_module_loader(&context, builder->module_loader);
            ComptimeValue const value = comptime_eval_expr(&context, expr->as.comptime.expr);
            if (value.kind == COMPTIME_ERROR) {
                char message[512];
                snprintf(message, sizeof(message),
                         "Unmaterialized comptime expression reached runtime IR: %s",
                         value.as.error.message ? value.as.error.message : "unknown error");
                ir_builder_set_error(builder, message);
                return nullptr;
            }
            ASTExpr* materialized =
                comptime_value_to_expr(arena, value, expr->location);
            if (!materialized || materialized->type == EXPR_COMPTIME) {
                ir_builder_set_error(
                    builder, "Comptime materialization did not produce a runtime literal");
                return nullptr;
            }
            return ir_builder_translate_expr(builder, materialized, symbols);
        }

        case EXPR_MACRO_CALL:
            ir_builder_set_error(
                builder, "Unexpanded language macro call reached runtime IR generation");
            return nullptr;

        default: {
            char message[128];
            snprintf(message, sizeof(message), "Unsupported expression type %d",
                     static_cast<int>(expr->type));
            ir_builder_set_error(builder, message);
            return nullptr;
        }
    }
}

static IRValue* translate_literal_expr(IRBuilder* builder, ASTExpr* expr) {
    switch (expr->type) {
        case EXPR_INTEGER:
            return ir_value_create_const_int(expr->as.integer_lit.value, IR_TYPE_I64);

        case EXPR_FLOAT:
            return ir_value_create_const_float(expr->as.float_lit.value, IR_TYPE_F64);

        case EXPR_STRING: {
            // String literals from the parser are not null-terminated
            // Create a null-terminated copy
            size_t const len = expr->as.string_lit.length;
            char* str_copy = static_cast<char*>(vj_heap_alloc(len + 1));
            if (!str_copy) {
                return nullptr;
            }
            memcpy(str_copy, expr->as.string_lit.value, len);
            str_copy[len] = '\0';
    IRValue* result = ir_builder_get_or_create_string(builder, str_copy, len);
    vj_heap_free(str_copy);
    return result;
        }

        case EXPR_BOOL:
            return ir_value_create_const_int(expr->as.bool_lit.value ? 1 : 0, IR_TYPE_I1);

        case EXPR_NULL:
            return ir_value_create_const_ptr(nullptr);

        default:
            return nullptr;
    }
}

IRValue* translate_interpolated_string_expr(IRBuilder* builder, ASTExpr* expr,
                                            SymbolTable* symbols) {
    if (!builder || !expr) {
        return nullptr;
    }

    const ASTInterpolatedStr* interp = &expr->as.interpolated;

    // For now, generate a runtime call to string_concat_parts
    // In the future, this could be optimized to compile-time concatenation
    // for constant expressions.

    // Count total parts
    size_t const part_count = interp->part_count;
    if (part_count == 0) {
        // Empty interpolated string becomes empty string literal
        return ir_builder_get_or_create_string(builder, "", 0);
    }

    // Allocate array for part values
    IRValue** part_values = static_cast<IRValue**>(vj_heap_calloc(part_count, sizeof(IRValue*)));
    if (!part_values) {
        return nullptr;
    }

    // Translate each part
    for (size_t i = 0; i < part_count; i++) {
        if (interp->parts[i].is_literal) {
            // Literal string part
            const char* str = interp->parts[i].as.string.value;
            size_t const len = interp->parts[i].as.string.length;

            // Create null-terminated copy
            char* str_copy = static_cast<char*>(vj_heap_alloc(len + 1));
            if (!str_copy) {
                vj_heap_free(part_values);
                return nullptr;
            }
            memcpy(str_copy, str, len);
            str_copy[len] = '\0';

            part_values[i] = ir_builder_get_or_create_string(builder, str_copy, len);
            vj_heap_free(str_copy);
        } else {
            // Expression part - needs to be converted to string
            IRValue* expr_val =
                ir_builder_translate_expr(builder, interp->parts[i].as.expr, symbols);
            if (!expr_val) {
                vj_heap_free(part_values);
                return nullptr;
            }

            // Generate runtime call to convert to string based on the value's type
            // The runtime provides _string_str (for int) and _string_str_float (for float)
            // and str() as a generic builtin
            IRType* val_type = expr_val->type;
            auto const val_type_view = vj::IRTypeView{val_type};
            const char* to_str_name = "_string_str";  // Default: integer to string

            if (val_type_view) {
                if (val_type_view.is_float()) {
                    to_str_name = "_string_str_float";
                } else if (val_type_view.is_pointer() ||
                           val_type_view.kind() == vj::IRTypeKindEnum::String) {
                    // Native and VM pipelines represent an already-materialized string as
                    // pointer-like IR. Do not pass it through integer stringification.
                    part_values[i] = expr_val;
                    continue;
                }
            }

            // Create function reference for the to_string runtime function
            IRType* str_type = ir_type_create_primitive(IR_TYPE_PTR);  // String pointer
            IRType* param_types[] = {val_type ? val_type : ir_type_create_primitive(IR_TYPE_I64)};
            IRType* func_type = ir_type_create_function_ex(str_type, param_types, 1, false);

            IRValue* to_str_func = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
            if (!to_str_func) {
                vj_heap_free(part_values);
                return nullptr;
            }
            to_str_func->kind = IR_VALUE_FUNCTION;
            to_str_func->name = vj_heap_strdup(to_str_name);
            to_str_func->type = func_type;

            // Build the call: str_result = to_str_name(expr_val)
            IRValue* args[] = {expr_val};
            IRValue* str_result = build_call(builder, to_str_func, args, 1, false);

            part_values[i] = str_result ? str_result : expr_val;
        }
    }

    // Generate call to runtime string concatenation function
    // For single part, just return it
    if (part_count == 1) {
        IRValue* result = part_values[0];
        vj_heap_free(part_values);
        return result;
    }

    // For multiple parts, generate concat calls
    // The runtime provides _string_concat(str1, str2) -> str
    // We chain these calls: concat(concat(p1, p2), p3)...

    // Create function reference for _string_concat
    IRType* str_type = ir_type_create_primitive(IR_TYPE_PTR);
    IRType* concat_param_types[] = {str_type, str_type};
    IRType* concat_func_type = ir_type_create_function_ex(str_type, concat_param_types, 2, false);

    IRValue* concat_func = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!concat_func) {
        vj_heap_free(part_values);
        return nullptr;
    }
    concat_func->kind = IR_VALUE_FUNCTION;
    concat_func->name = vj_heap_strdup("_string_concat");
    concat_func->type = concat_func_type;

    // Chain concatenation: result = concat(concat(concat(p1, p2), p3), p4)...
    IRValue* result = part_values[0];
    for (size_t i = 1; i < part_count; i++) {
        IRValue* args[] = {result, part_values[i]};
        IRValue* new_result = build_call(builder, concat_func, args, 2, false);
        if (!new_result) {
            // If build_call fails, keep previous result
            break;
        }
        result = new_result;
    }

    vj_heap_free(part_values);
    return result;
}

static bool ir_capture_matches(IRBuilder* builder, IRFunction* function,
                               size_t index, const Symbol* binding) {
    if (!binding) return false;
    const auto found = builder->capture_bindings.find(function);
    return found != builder->capture_bindings.end() &&
           index < found->second.size() && found->second[index] == binding;
}

static IRValue* translate_identifier_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTIdentifier const* ident = &expr->as.identifier;

    // Create null-terminated copy of the identifier name
    // (AST identifiers may not be null-terminated)
    char name_buf[256];
    size_t const len = ident->length < sizeof(name_buf) - 1 ? ident->length : sizeof(name_buf) - 1;
    memcpy(name_buf, ident->name, len);
    name_buf[len] = '\0';

    // Checked declarations and references share identity, including shadowed
    // names. External bindings below retain environment-specific transport.
    if (ident->checked_binding) {
        IRValue* value = ir_builder_get_symbol_value(builder, ident->checked_binding);
        if (value && ir_capture_value_belongs_to_function(value, builder->current_function)) {
            return vj::IRValueView{value}.type().is_pointer()
                ? build_load(builder, value) : value;
        }
    }

    // Check if this is a captured variable (closure upvalue).
    // Captures still need dedicated load/store instructions, but ordinary parameters
    // should resolve through their entry-block alloca bindings like any other local.
    if (builder->current_function) {
        if (builder->current_function->is_closure && builder->current_function->capture_names) {
            for (size_t i = 0; i < builder->current_function->capture_count; i++) {
                if (ir_capture_matches(builder, builder->current_function, i, ident->checked_binding)) {
                    // If the captured variable is a global, access it directly rather
                    // than through the closure upvalue mechanism.  Globals are shared
                    // state; reading them via a closed upvalue would return a stale
                    // snapshot taken when the closure was created.
                    const Symbol* outer_sym2 = ident->checked_binding;
                    if (outer_sym2) {
                        IRValue* outer_val2 = ir_builder_get_symbol_value(builder, outer_sym2);
                        if (outer_val2 && outer_val2->kind == IR_VALUE_GLOBAL) {
                            return build_load(builder, outer_val2);
                        }
                    }

                    // Emit IR_LOAD_CAPTURE instruction to load the captured variable
                    // Get the capture's actual type (not just I64)
                    IRType* capture_type = ir_type_create_primitive(IR_TYPE_I64);
                    if (builder->current_function->capture_types &&
                        builder->current_function->capture_types[i]) {
                        capture_type = builder->current_function->capture_types[i];
                    }

                    IRInstruction* inst = ir_inst_create(IR_LOAD_CAPTURE, capture_type);
                    IRValue* idx_val = ir_value_create_const_int((int64_t)i, IR_TYPE_I64);
                    ir_inst_add_operand(inst, idx_val);

                    IRValue* result = ir_builder_create_temp(builder, capture_type);
                    inst->result = result;
                    result->reg.def = inst;

                    ir_block_append_inst(builder->current_block, inst);
                    return result;
                }
            }
        }
    }

    // Check local variables (for pattern-bound variables)
    IRValue* local_var = ir_builder_get_local_var(builder, name_buf);
    if (local_var &&
        !ir_capture_value_belongs_to_function(local_var, builder->current_function)) {
        local_var = nullptr;
    }
    if (local_var) {
        if (vj::IRValueView{local_var}.type().is_pointer()) {
            return build_load(builder, local_var);
        }
        return local_var;
    }

    const Symbol* sym = symbol_table_lookup(symbols, name_buf);
    if (!sym) {
        Scope const* global_scope = symbol_table_global_scope(symbols);
        if (global_scope) {
            sym = symbol_table_lookup_in_scope(global_scope, name_buf);
        }
    }
    if (!sym) {
        // Some nested/lambda paths may still reference a raw IR parameter before the
        // semantic symbol binding is available. Keep that as a narrow fallback only.
        if (builder->current_function) {
            for (size_t i = 0; i < builder->current_function->param_count; i++) {
                IRValue* param = builder->current_function->params[i];
                if (param && param->name && strcmp(param->name, name_buf) == 0) {
                    return param;
                }
            }
        }

        ir_builder_set_error(builder, "Undefined identifier: %s", name_buf);
        return nullptr;
    }
    const char* base_link_name = ir_builder_get_symbol_link_name(sym);
    char function_link_name_buf[1024];
    const char* link_name =
        ir_builder_get_symbol_function_link_name(builder, sym, base_link_name,
                                                 function_link_name_buf,
                                                 sizeof(function_link_name_buf));
    if (!link_name) {
        link_name = name_buf;
    }

    // Check if this is a builtin function
    if (sym->kind == SYMBOL_FUNCTION && symbol_has_flags(sym, SYMBOL_FLAG_BUILTIN)) {
        return ir_builder_make_shallow_function_ref_from_symbol(builder, sym, name_buf);
    }

    // Imported functions need their source module entry point compiled before
    // the VM can resolve the generated global function reference.
    if (sym->kind == SYMBOL_FUNCTION && (sym->flags & SYMBOL_FLAG_IMPORTED)) {
        const char* imported_origin =
            ir_function_symbol_origin(builder, symbols, sym, sym->module_path);
        return ir_builder_make_function_ref_from_symbol(builder, symbols, sym,
                                                        imported_origin, name_buf);
    }

    // Check if this is a user-defined function
    if (sym->kind == SYMBOL_FUNCTION) {
        if (!symbol_has_flags(sym, SYMBOL_FLAG_BUILTIN) &&
            !symbol_has_flags(sym, SYMBOL_FLAG_IMPORTED) &&
            builder->current_source_module_path &&
            builder->current_source_module_path[0] != '\0') {
            IRValue* sibling_ref = ir_builder_make_module_sibling_function_ref(
                builder, symbols, sym, builder->current_source_module_path, name_buf);
            if (!sibling_ref) {
                sibling_ref = ir_builder_make_module_sibling_typed_function_ref(
                    builder, symbols, sym, builder->current_source_module_path, name_buf);
            }
            if (sibling_ref) {
                return sibling_ref;
            }
        }
        IRValue* typed_ref = ir_builder_make_function_ref_from_symbol(
            builder, symbols, sym, builder->current_source_module_path, name_buf);
        if (typed_ref) {
            return typed_ref;
        }
        return ir_builder_make_shallow_function_ref_from_symbol(builder, sym, name_buf);
    }

    // Check if this is an enum type or struct type (used as namespace for variants)
    if (sym->kind == SYMBOL_ENUM || sym->kind == SYMBOL_STRUCT) {
        // Return a special marker value for the type itself
        // This will be used when accessing enum variants like Color::Blue
        IRValue* value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!value) {
            return nullptr;
        }
        value->kind = IR_VALUE_CONSTANT;
        value->type = ir_type_create_primitive(IR_TYPE_I64);
        value->constant.i = 0;  // Dummy value for type reference
        value->name = vj_heap_strdup(link_name);
        return value;
    }

    // A module-level const is a compile-time value, not mutable storage.  The
    // native backend must materialize it at each use; loading the backing
    // global makes the value depend on link-time/global-init state and can
    // silently turn a non-zero limit into zero in a folded imported module.
    ASTVarDecl const* const_decl = ir_builder_get_symbol_variable_decl(sym);
    if (const_decl && const_decl->binding_kind == ASTBindingKind::AST_BINDING_CONST &&
        const_decl->initializer && sym->type &&
        (type_is_primitive(sym->type) || const_decl->initializer->type == EXPR_STRING)) {
        if (const_decl->initializer->type == EXPR_STRING) {
            return ir_builder_get_or_create_string(
                builder, const_decl->initializer->as.string_lit.value,
                const_decl->initializer->as.string_lit.length);
        }
        IRValue* const_value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!const_value) {
            ir_builder_set_error(builder, "Memory allocation failed");
            return nullptr;
        }
        const_value->kind = IR_VALUE_CONSTANT;
        const_value->type = ir_builder_ast_type_to_ir(builder, sym->type);
        const_value->name = vj_heap_strdup(link_name);
        int64_t const_int = 0;
        if (const_decl->initializer->type == EXPR_FLOAT) {
            const_value->constant.f = const_decl->initializer->as.float_lit.value;
            return const_value;
        }
        if (ir_eval_const_int_expr(builder, const_decl->initializer, symbols, 0, &const_int)) {
            const_value->constant.i = const_int;
            return const_value;
        }
        vj_heap_free(const_value->name);
        vj_heap_free(const_value);
    }

    IRValue* var_ptr = ir_builder_get_symbol_value(builder, sym);
    if (var_ptr) {
        // Parameters and mutable locals are normalized to stack slots at function entry.
        // Reads must prefer that canonical storage so later assignments are visible.
        if (vj::IRValueView{var_ptr}.type().is_pointer()) {
            return build_load(builder, var_ptr);
        }

        // For functions, return the function value directly (no load needed)
        if (sym->kind == SYMBOL_FUNCTION) {
            return var_ptr;
        }

        return var_ptr;
    }

    if (builder->current_function) {
        for (size_t i = 0; i < builder->current_function->param_count; i++) {
            IRValue* param = builder->current_function->params[i];
            if (param && param->name && strcmp(param->name, name_buf) == 0) {
                return param;
            }
        }
    }

    if (!var_ptr) {
        // Check if this is an imported symbol
        if (sym->flags & SYMBOL_FLAG_IMPORTED) {
            // For imported symbols, we create an external reference
            // For constants, we return the value directly
            // For variables/functions, we create an external reference

            if (sym->kind == SYMBOL_VARIABLE || sym->kind == SYMBOL_ENUM ||
                sym->kind == SYMBOL_STRUCT) {
                // Imported constants may be materialized directly, but imported mutable and
                // immutable variables must remain external storage references.
                IRValue* const_val = nullptr;
                ASTVarDecl const* var_decl = ir_builder_get_symbol_variable_decl(sym);
                if (var_decl && var_decl->binding_kind == ASTBindingKind::AST_BINDING_CONST &&
                    var_decl->initializer && sym->type &&
                    (type_is_primitive(sym->type) ||
                     var_decl->initializer->type == EXPR_STRING)) {
                    if (var_decl->initializer->type == EXPR_STRING) {
                        return ir_builder_get_or_create_string(
                            builder, var_decl->initializer->as.string_lit.value,
                            var_decl->initializer->as.string_lit.length);
                    }
                    // For imported constants, we need the actual value from the module
                    // Try to extract it from the declaration
                    const_val = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                    const_val->kind = IR_VALUE_CONSTANT;

                    // Convert the type - but check for errors
                    IRType* const_ir_type = ir_builder_ast_type_to_ir(builder, sym->type);
                    if (!const_ir_type || builder->error_message) {
                        vj_heap_free(const_val);
                        return nullptr;
                    }

                    const_val->type = const_ir_type;
                    const_val->name = vj_heap_strdup(link_name);

                    // Try to extract the constant value from the declaration if available
                    if (var_decl->initializer) {
                        int64_t const_int = 0;
                        if (var_decl->initializer->type == EXPR_FLOAT) {
                            const_val->constant.f = var_decl->initializer->as.float_lit.value;
                        } else if (ir_eval_const_int_expr(builder, var_decl->initializer, symbols, 0,
                                                          &const_int)) {
                            const_val->constant.i = const_int;
                        } else {
                            vj_heap_free(const_val->name);
                            vj_heap_free(const_val);
                            const_val = nullptr;
                        }
                        if (const_val) return const_val;
                    }
                }

                // For non-constant variables, create an external reference
                IRValue* external = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                if (!external) {
                    ir_builder_set_error(builder, "Memory allocation failed");
                    return nullptr;
                }

                external->kind = IR_VALUE_GLOBAL;
                external->id = builder->module->next_value_id++;
                char global_link_name_buf[1024];
                const char* global_link_name = ir_builder_get_symbol_global_link_name(
                    builder, sym, link_name, global_link_name_buf, sizeof(global_link_name_buf));
                external->name = vj_heap_strdup(global_link_name ? global_link_name : link_name);
                external->type = ir_type_create_pointer(
                    sym->type ? ir_builder_ast_type_to_ir(builder, sym->type)
                              : ir_type_create_primitive(IR_TYPE_I64));

                // Cache this external reference
                ir_builder_set_symbol_value(builder, sym, external);

                // For enum/struct types used as namespace, return the type marker
                if (sym->kind == SYMBOL_ENUM || sym->kind == SYMBOL_STRUCT) {
                    return external;
                }

                return build_load(builder, external);
            }
            if (sym->kind == SYMBOL_FUNCTION) {
                // Create external function reference
                IRValue* external = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                if (!external) {
                    ir_builder_set_error(builder, "Memory allocation failed");
                    return nullptr;
                }

                external->kind = IR_VALUE_FUNCTION;
                external->id = builder->module->next_value_id++;
                external->name = vj_heap_strdup(link_name);
                external->function_effect = ir_builder_function_effect(builder, symbols, sym);
                external->function_effects = sym->function_effects;

                // Set type based on symbol's function type
                if (sym->type && type_is_function(sym->type)) {
                    Type* ret_type = type_function_return(sym->type);
                    IRType* return_ir_type = ret_type ? ir_builder_ast_type_to_ir(builder, ret_type)
                                                      : ir_type_create_primitive(IR_TYPE_VOID);
                    external->type = ir_type_create_function(return_ir_type, nullptr, 0);
                } else {
                    external->type =
                        ir_type_create_function(ir_type_create_primitive(IR_TYPE_VOID), nullptr, 0);
                }

                // Cache this external reference
                ir_builder_set_symbol_value(builder, sym, external);

                return external;
            }
        }

        // Check if this is a module-level variable that hasn't been compiled into IR yet.
        // This can happen when:
        // 1. We're compiling a function from an imported module using that module's semantic symbol table
        // 2. The function references a module-level variable from that same module
        // 3. The variable exists in the semantic symbol table but hasn't been added to the builder's symbol_map
        if (sym->kind == SYMBOL_VARIABLE && sym->scope_depth == 0) {
            // Create an external reference for this module-level variable
            IRValue* external = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
            if (!external) {
                ir_builder_set_error(builder, "Memory allocation failed");
                return nullptr;
            }

            external->kind = IR_VALUE_GLOBAL;
            external->id = builder->module->next_value_id++;
            char global_link_name_buf[1024];
            const char* global_link_name = ir_builder_get_symbol_global_link_name(
                builder, sym, link_name, global_link_name_buf, sizeof(global_link_name_buf));
            external->name = vj_heap_strdup(global_link_name ? global_link_name : link_name);

            // Try to get the type from the symbol
            IRType* value_type = ir_type_create_primitive(IR_TYPE_I64);
            if (sym->type) {
                IRType* resolved_type = ir_builder_ast_type_to_ir(builder, sym->type);
                if (resolved_type) {
                    value_type = resolved_type;
                }
            }
            external->type = ir_type_create_pointer(value_type);

            // Cache this external reference so subsequent lookups find it
            ir_builder_set_symbol_value(builder, sym, external);

            return build_load(builder, external);
        }

        ir_builder_set_error(builder, "Variable not found in IR: %s", name_buf);
        return nullptr;
    }

    // Load value from variable
    return build_load(builder, var_ptr);
}

static const char* ir_operator_method_name(ASTTokenKind op) {
    switch (op) {
        case ast_token_kind(TOKEN_PLUS): return "+";
        case ast_token_kind(TOKEN_MINUS): return "-";
        case ast_token_kind(TOKEN_STAR): return "*";
        case ast_token_kind(TOKEN_SLASH): return "/";
        case ast_token_kind(TOKEN_MODULO): return "%";
        case ast_token_kind(TOKEN_POWER): return "**";
        case ast_token_kind(TOKEN_EQUAL): return "==";
        case ast_token_kind(TOKEN_NOT_EQUAL): return "!=";
        case ast_token_kind(TOKEN_LESS): return "<";
        case ast_token_kind(TOKEN_GREATER): return ">";
        case ast_token_kind(TOKEN_LESS_EQUAL): return "<=";
        case ast_token_kind(TOKEN_GREATER_EQUAL): return ">=";
        case ast_token_kind(TOKEN_BIT_AND): return "&";
        case ast_token_kind(TOKEN_BIT_OR): return "|";
        case ast_token_kind(TOKEN_BIT_XOR): return "^";
        case ast_token_kind(TOKEN_BIT_NOT): return "~";
        case ast_token_kind(TOKEN_NOT): return "!";
        case ast_token_kind(TOKEN_LEFT_SHIFT): return "<<";
        case ast_token_kind(TOKEN_RIGHT_SHIFT): return ">>";
        case ast_token_kind(TOKEN_LBRACKET): return "[]";
        default: return nullptr;
    }
}

static IRValue* translate_operator_call(IRBuilder* builder, ASTTokenKind op,
                                        ASTExpr* receiver_expr, ASTExpr* argument_expr,
                                        SymbolTable* symbols) {
    const char* operator_name = ir_operator_method_name(op);
    if (!operator_name) return nullptr;
    Type* left_type = ir_builder_get_semantic_expr_type(builder, receiver_expr, symbols);
    left_type = left_type ? type_resolve(left_type) : nullptr;
    if (!left_type || !type_is_struct(left_type)) return nullptr;
    const char* owner_name = type_struct_name(left_type);
    if (!owner_name) return nullptr;

    char qualified_name[512];
    int const written =
        snprintf(qualified_name, sizeof(qualified_name), "%s::%s", owner_name, operator_name);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) return nullptr;
    Symbol const* method_sym = symbol_table_lookup(symbols, qualified_name);
    const char* owner_module_path = nullptr;
    if (Symbol const* owner_sym = symbol_table_lookup(symbols, owner_name);
        owner_sym && (owner_sym->flags & SYMBOL_FLAG_IMPORTED) && builder->module_loader) {
        VJModule const* owner_module = module_loader_resolve_imported_symbol_owner(
            static_cast<VJModuleLoader*>(builder->module_loader), owner_sym,
            builder->current_source_module_path, nullptr);
        SymbolTable const* owner_symbols = ir_module_semantic_symbols_for_lookup(builder, owner_module);
        if (owner_symbols) {
            Symbol const* imported_method = symbol_table_lookup(owner_symbols, qualified_name);
            if (imported_method && imported_method->kind == SYMBOL_FUNCTION) {
                method_sym = imported_method;
                owner_module_path = owner_module && owner_module->resolved_path
                                        ? owner_module->resolved_path
                                        : owner_sym->module_path;
            }
        }
    }
    if (!method_sym || method_sym->kind != SYMBOL_FUNCTION || !method_sym->type) return nullptr;

    char linked_name[1024];
    const char* operator_module_path = owner_module_path
                                           ? owner_module_path
                                           : (method_sym->module_path
                                                  ? method_sym->module_path
                                                  : builder->current_source_module_path);
    const char* operator_link_name =
        method_sym->link_name ? method_sym->link_name : qualified_name;
    const char* callable_name = ir_builder_format_function_link_name(
        builder, operator_module_path, operator_link_name, linked_name,
        sizeof(linked_name));
    if (!callable_name) return nullptr;

    IRFunction const* method_func = nullptr;
    for (IRFunction const* fn = builder->module->first_function; fn; fn = fn->next) {
        if (fn->name && strcmp(fn->name, callable_name) == 0) {
            method_func = fn;
            break;
        }
    }
    IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!func_ref) return nullptr;
    func_ref->kind = IR_VALUE_FUNCTION;
    if (method_func) {
        func_ref->type = method_func->type;
    } else {
        Type* return_type = type_function_return(method_sym->type);
        IRType* ir_return = return_type
                                ? ir_builder_ast_type_to_ir(builder, return_type)
                                : ir_type_create_primitive(IR_TYPE_I64);
        func_ref->type = ir_type_create_function(ir_return, nullptr, 0);
    }
    func_ref->name = vj_heap_strdup(callable_name);

    IRValue* args[2] = {ir_builder_translate_expr(builder, receiver_expr, symbols), nullptr};
    if (!args[0]) return nullptr;
    size_t arg_count = 1;
    if (argument_expr) {
        args[1] = ir_builder_translate_expr(builder, argument_expr, symbols);
        if (!args[1]) return nullptr;
        arg_count = 2;
    }
    return build_call(builder, func_ref, args, arg_count, false);
}

static IRValue* build_is_not_null(IRBuilder* builder, IRValue* value) {
    if (!builder || !value) {
        return nullptr;
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (value->type && value->type->kind == IR_TYPE_NULLABLE && value->type->nullable_inner &&
        (value->type->nullable_inner->kind == IR_TYPE_I1 ||
         value->type->nullable_inner->kind == IR_TYPE_I64 ||
         value->type->nullable_inner->kind == IR_TYPE_F64 ||
         value->type->nullable_inner->kind == IR_TYPE_STRING ||
         value->type->nullable_inner->kind == IR_TYPE_BYTES ||
         value->type->nullable_inner->kind == IR_TYPE_ARRAY)) {
        auto* boolean = ir_builder_canonical_primitive_type(builder, IR_TYPE_I1);
        if (!boolean) { ir_builder_set_error(builder, "Cannot allocate optional presence type"); return nullptr; }
        auto* has = ir_inst_create(IR_OPTIONAL_HAS, boolean);
        if (!has) { ir_builder_set_error(builder, "Cannot allocate optional presence instruction"); return nullptr; }
        ir_block_append_inst(builder->current_block, has);
        auto* presence = ir_value_create_register(boolean, "optional.present");
        if (!presence) { ir_builder_set_error(builder, "Cannot allocate optional presence value"); return nullptr; }
        has->result = presence; presence->reg.def = has;
        ir_inst_add_operand(has, value);
        return presence;
    }
#endif
    // Tagged-any null is a non-zero NaN-box value; compare through any-equality.
    auto const value_type_view = vj::IRValueView{value}.type();
    if (value_type_view &&
        (value_type_view.kind() == vj::IRTypeKindEnum::Any || value_type_view.is_pointer())) {
        IRValue* null_value = ir_value_create_const_ptr(nullptr);
        return build_cmp(builder, IR_CMP_NE, value, null_value);
    }

    // Non-nullable value types are never null under JS-style nullish rules.
    return ir_value_create_const_int(1, IR_TYPE_I1);
}

static IRValue* translate_null_coalesce_expr(IRBuilder* builder, ASTExpr* expr,
                                             SymbolTable* symbols) {
    ASTBinaryExpr const* binary = &expr->as.binary;
    IRValue* lhs = ir_builder_translate_expr(builder, binary->left, symbols);
    if (!lhs) {
        return nullptr;
    }

    IRType* result_type = ir_builder_get_expr_type(builder, expr, symbols);
    if (!result_type) {
        result_type = lhs->type ? lhs->type : ir_type_create_primitive(IR_TYPE_ANY);
    }

    IRValue* result_ptr = build_alloca(builder, result_type, "coalesce.result");
    IRBasicBlock* not_null_block = ir_builder_create_block(builder, "coalesce.not_null");
    IRBasicBlock* rhs_block = ir_builder_create_block(builder, "coalesce.rhs");
    IRBasicBlock* merge_block = ir_builder_create_block(builder, "coalesce.merge");
    if (!result_ptr || !not_null_block || !rhs_block || !merge_block) {
        return nullptr;
    }

    IRValue* is_present = build_is_not_null(builder, lhs);
    if (!is_present) {
        return nullptr;
    }
    build_branch(builder, is_present, not_null_block, rhs_block);

    ir_builder_set_insert_point(builder, not_null_block);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (lhs->type && lhs->type->kind == IR_TYPE_NULLABLE && lhs->type->nullable_inner &&
        result_type->kind != IR_TYPE_NULLABLE &&
        (lhs->type->nullable_inner->kind == IR_TYPE_I1 ||
         lhs->type->nullable_inner->kind == IR_TYPE_I64 ||
         lhs->type->nullable_inner->kind == IR_TYPE_F64 ||
         lhs->type->nullable_inner->kind == IR_TYPE_STRING ||
         lhs->type->nullable_inner->kind == IR_TYPE_BYTES ||
         lhs->type->nullable_inner->kind == IR_TYPE_ARRAY)) {
        auto* inner = lhs->type->nullable_inner;
        auto* unwrap = ir_inst_create(IR_OPTIONAL_UNWRAP, inner);
        if (!unwrap) { ir_builder_set_error(builder, "Cannot allocate coalesce unwrap instruction"); return nullptr; }
        ir_block_append_inst(builder->current_block, unwrap);
        auto* present = ir_value_create_register(inner, "coalesce.present");
        if (!present) { ir_builder_set_error(builder, "Cannot allocate coalesce unwrap value"); return nullptr; }
        unwrap->result = present; present->reg.def = unwrap;
        ir_inst_add_operand(unwrap, lhs);
        lhs = present;
    }
#endif
    build_store(builder, lhs, result_ptr);
    build_jump(builder, merge_block);

    ir_builder_set_insert_point(builder, rhs_block);
    IRValue* rhs = ir_builder_translate_expr(builder, binary->right, symbols);
    if (!rhs) {
        return nullptr;
    }
    build_store(builder, rhs, result_ptr);
    build_jump(builder, merge_block);

    ir_builder_set_insert_point(builder, merge_block);
    return build_load(builder, result_ptr);
}

static IRValue* translate_member_access_on_value(IRBuilder* builder, IRValue* object,
                                                  const char* member_name, size_t member_length,
                                                  SymbolTable* symbols, ASTExpr* object_expr) {
    if (!builder || !object || !member_name) {
        return nullptr;
    }

    Type* semantic_object_type =
        object_expr ? ir_builder_get_semantic_expr_type(builder, object_expr, symbols) : nullptr;
    Type const* resolved_object_type = type_resolve(semantic_object_type);
    const bool nullable_struct_receiver =
        resolved_object_type &&
        vj::TypeView(resolved_object_type).kind() == vj::TypeKindEnum::Struct &&
        type_is_nullable(resolved_object_type);
    // Optional chains on any/object/null/ptr values are dynamic JSON member lookups.
    // Typed struct receivers still use IR_STRUCT_GET via the fallback below.
    auto const object_type_view = vj::IRValueView{object}.type();
    const bool dynamic_object =
        ((object_type_view &&
          (object_type_view.kind() == vj::IRTypeKindEnum::Any || object_type_view.is_pointer()) &&
         !nullable_struct_receiver)) ||
        ((resolved_object_type != nullptr) &&
         (vj::TypeView(resolved_object_type).kind() == vj::TypeKindEnum::Any ||
          vj::TypeView(resolved_object_type).kind() == vj::TypeKindEnum::Object ||
          vj::TypeView(resolved_object_type).kind() == vj::TypeKindEnum::Null ||
          (type_is_nullable(resolved_object_type) && !nullable_struct_receiver)));

    if (dynamic_object) {
        const Symbol* getter = symbol_table_lookup(symbols, "_json_object_get_value");
        if (!getter || getter->kind != SYMBOL_FUNCTION) {
            ir_builder_set_error(builder, "JSON object member runtime contract is unavailable");
            return nullptr;
        }
        IRValue* function = ir_builder_make_function_ref_from_symbol(
            builder, symbols, getter, nullptr, "_json_object_get_value");
        if (!function) {
            ir_builder_set_error(builder, "Unable to resolve JSON object member runtime");
            return nullptr;
        }
        IRValue* key = ir_builder_get_or_create_string(builder, member_name, member_length);
        IRValue* args[2] = {object, key};
        return build_call(builder, function, args, 2, false);
    }

    // Fall back to the full member translator for typed structs/modules.
    if (!object_expr) {
        ir_builder_set_error(builder, "optional member access requires an object expression");
        return nullptr;
    }
    ASTExpr member_expr;
    memset(&member_expr, 0, sizeof(member_expr));
    member_expr.type = EXPR_MEMBER;
    member_expr.location = object_expr->location;
    member_expr.as.member.object = object_expr;
    member_expr.as.member.member = member_name;
    member_expr.as.member.member_length = member_length;
    return translate_member_expr(builder, &member_expr, symbols);
}

static IRValue* translate_optional_member_expr(IRBuilder* builder, ASTExpr* expr,
                                                SymbolTable* symbols) {
    ASTBinaryExpr const* binary = &expr->as.binary;
    if (!binary->right || binary->right->type != EXPR_IDENTIFIER) {
        ir_builder_set_error(builder, "optional member access requires an identifier");
        return nullptr;
    }

    IRValue* object = ir_builder_translate_expr(builder, binary->left, symbols);
    if (!object) {
        return nullptr;
    }

    IRType* result_type = ir_builder_get_expr_type(builder, expr, symbols);
    if (!result_type) {
        result_type = ir_type_create_primitive(IR_TYPE_ANY);
    }

    IRValue* result_ptr = build_alloca(builder, result_type, "optional.result");
    IRBasicBlock* not_null_block = ir_builder_create_block(builder, "optional.not_null");
    IRBasicBlock* null_block = ir_builder_create_block(builder, "optional.null");
    IRBasicBlock* merge_block = ir_builder_create_block(builder, "optional.merge");
    if (!result_ptr || !not_null_block || !null_block || !merge_block) {
        return nullptr;
    }

    IRValue* is_present = build_is_not_null(builder, object);
    if (!is_present) {
        return nullptr;
    }
    build_branch(builder, is_present, not_null_block, null_block);

    ir_builder_set_insert_point(builder, not_null_block);
    IRValue* field = translate_member_access_on_value(
        builder, object, binary->right->as.identifier.name,
        binary->right->as.identifier.length, symbols, binary->left);
    if (!field) {
        return nullptr;
    }
    build_store(builder, field, result_ptr);
    build_jump(builder, merge_block);

    ir_builder_set_insert_point(builder, null_block);
    build_store(builder, ir_value_create_const_ptr(nullptr), result_ptr);
    build_jump(builder, merge_block);

    ir_builder_set_insert_point(builder, merge_block);
    return build_load(builder, result_ptr);
}

static IRValue* translate_binary_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTBinaryExpr const* binary = &expr->as.binary;

    ASTTokenKind const op = binary->op;
    if (op == ast_token_kind(TOKEN_QUESTION_QUESTION) ||
        op == ast_token_kind(TOKEN_QUESTION_COLON)) {
        return translate_null_coalesce_expr(builder, expr, symbols);
    }
    if (op == ast_token_kind(TOKEN_QUESTION_DOT)) {
        return translate_optional_member_expr(builder, expr, symbols);
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if ((op == ast_token_kind(TOKEN_EQUAL) || op == ast_token_kind(TOKEN_NOT_EQUAL)) &&
        binary->left && binary->right &&
        (binary->left->type == EXPR_NULL || binary->right->type == EXPR_NULL)) {
        ASTExpr* value_expr = binary->left->type == EXPR_NULL ? binary->right : binary->left;
        IRType* checked = value_expr->inferred_type
            ? ir_builder_ast_type_to_ir(builder, value_expr->inferred_type) : nullptr;
        if (checked && checked->kind == IR_TYPE_NULLABLE && checked->nullable_inner &&
            (checked->nullable_inner->kind == IR_TYPE_I1 || checked->nullable_inner->kind == IR_TYPE_I64 ||
             checked->nullable_inner->kind == IR_TYPE_F64 || checked->nullable_inner->kind == IR_TYPE_STRING ||
             checked->nullable_inner->kind == IR_TYPE_BYTES)) {
            // Primitive optionals carry presence independently of their payload.
            // A null comparison must test presence, not an opaque pointer or zero.
            IRValue* value = ir_builder_translate_expr(builder, value_expr, symbols);
            IRType* boolean = ir_builder_canonical_primitive_type(builder, IR_TYPE_I1);
            if (!value || !boolean) return nullptr;
            IRInstruction* has = ir_inst_create(IR_OPTIONAL_HAS, boolean);
            if (!has) { ir_builder_set_error(builder, "Cannot allocate optional null comparison"); return nullptr; }
            ir_block_append_inst(builder->current_block, has);
            IRValue* presence = ir_value_create_register(boolean, "optional.present");
            if (!presence) { ir_builder_set_error(builder, "Cannot allocate optional comparison result"); return nullptr; }
            has->result = presence; presence->reg.def = has;
            ir_inst_add_operand(has, value);
            if (op == ast_token_kind(TOKEN_NOT_EQUAL)) return presence;
            IRInstruction* negate = ir_inst_create(IR_LOG_NOT, boolean);
            if (!negate) { ir_builder_set_error(builder, "Cannot allocate optional absence comparison"); return nullptr; }
            ir_block_append_inst(builder->current_block, negate);
            IRValue* absent = ir_builder_create_temp(builder, boolean);
            if (!absent) { ir_builder_set_error(builder, "Cannot allocate optional absence result"); return nullptr; }
            negate->result = absent; absent->reg.def = negate;
            ir_inst_add_operand(negate, presence);
            return absent;
        }
    }
#endif

    if (IRValue* overloaded = translate_operator_call(
            builder, op, binary->left, binary->right, symbols)) {
        return ir_builder_refine_expr_result_type(builder, expr, symbols, overloaded);
    }

    // Logical AND/OR are control-flow expressions. Lowering them as eager
    // binary opcodes evaluates the right-hand side even when the left operand
    // already determines the result.
    if (op == ast_token_kind(TOKEN_AND) || op == ast_token_kind(TOKEN_OR)) {
        IRValue* lhs = ir_builder_translate_expr(builder, binary->left, symbols);
        if (!lhs) return nullptr;

        IRType* bool_type = ir_type_create_primitive(IR_TYPE_I1);
        IRValue* result_ptr = build_alloca(builder, bool_type, "logical.result");
        IRBasicBlock* rhs_block = ir_builder_create_block(builder, "logical.rhs");
        IRBasicBlock* short_block = ir_builder_create_block(builder, "logical.short");
        IRBasicBlock* merge_block = ir_builder_create_block(builder, "logical.merge");
        if (!result_ptr || !rhs_block || !short_block || !merge_block) return nullptr;

        if (op == ast_token_kind(TOKEN_AND)) {
            build_branch(builder, lhs, rhs_block, short_block);
        } else {
            build_branch(builder, lhs, short_block, rhs_block);
        }

        ir_builder_set_insert_point(builder, short_block);
        build_store(builder, ir_value_create_const_int(op == ast_token_kind(TOKEN_OR) ? 1 : 0,
                                                        IR_TYPE_I1),
                    result_ptr);
        build_jump(builder, merge_block);

        ir_builder_set_insert_point(builder, rhs_block);
        IRValue* rhs = ir_builder_translate_expr(builder, binary->right, symbols);
        if (!rhs) return nullptr;
        build_store(builder, rhs, result_ptr);
        build_jump(builder, merge_block);

        ir_builder_set_insert_point(builder, merge_block);
        return build_load(builder, result_ptr);
    }

    IRValue* lhs = ir_builder_translate_expr(builder, binary->left, symbols);
    if (!lhs) {
        return nullptr;
    }

    IRValue* rhs = ir_builder_translate_expr(builder, binary->right, symbols);
    if (!rhs) {
        return nullptr;
    }

    if (op == ast_token_kind(TOKEN_POWER)) {
        auto promote_to_float = [builder](IRValue* value) -> IRValue* {
            IRType* float_type = ir_type_create_primitive(IR_TYPE_F64);
            IRInstruction* cast = ir_inst_create(IR_ITOF, float_type);
            ir_inst_add_operand(cast, value);
            IRValue* result = ir_builder_create_temp(builder, float_type);
            cast->result = result;
            result->reg.def = cast;
            ir_block_append_inst(builder->current_block, cast);
            return result;
        };
        auto const lhs_type_view = vj::IRTypeView{lhs->type};
        auto const rhs_type_view = vj::IRTypeView{rhs->type};
        bool const result_is_int = lhs_type_view.is_integer() && rhs_type_view.is_integer();
        if (!lhs_type_view.is_float()) {
            lhs = promote_to_float(lhs);
        }
        if (!rhs_type_view.is_float()) {
            rhs = promote_to_float(rhs);
        }
        IRType* float_type = ir_type_create_primitive(IR_TYPE_F64);
        IRType* params[] = {float_type, float_type};
        IRValue* pow_func = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!pow_func) return nullptr;
        pow_func->kind = IR_VALUE_FUNCTION;
        pow_func->name = vj_heap_strdup("pow");
        pow_func->type = ir_type_create_function_ex(float_type, params, 2, false);
        IRValue* args[] = {lhs, rhs};
        IRValue* result = build_call(builder, pow_func, args, 2, false);
        if (!result || !result_is_int) return result;
        IRType* int_type = ir_type_create_primitive(IR_TYPE_I64);
        IRInstruction* cast = ir_inst_create(IR_FTOI, int_type);
        ir_inst_add_operand(cast, result);
        IRValue* int_result = ir_builder_create_temp(builder, int_type);
        cast->result = int_result;
        int_result->reg.def = cast;
        ir_block_append_inst(builder->current_block, cast);
        return int_result;
    }

    // Comparison operators
    if (op == ast_token_kind(TOKEN_EQUAL) || op == ast_token_kind(TOKEN_NOT_EQUAL) ||
        op == ast_token_kind(TOKEN_LESS) || op == ast_token_kind(TOKEN_GREATER) ||
        op == ast_token_kind(TOKEN_LESS_EQUAL) || op == ast_token_kind(TOKEN_GREATER_EQUAL)) {
        IROpcode const cmp_op = get_cmp_opcode(op);
        return build_cmp(builder, cmp_op, lhs, rhs);
    }

    // Arithmetic/bitwise operators
    IROpcode const binop = get_binop_opcode(op);
    if (binop == IR_NOP) {
        ir_builder_set_error(builder, "Invalid binary operator");
        return nullptr;
    }

    return build_binop(builder, binop, lhs, rhs);
}

static IRValue* translate_unary_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTUnaryExpr const* unary = &expr->as.unary;

    // Handle increment and decrement operators specially
    ASTTokenKind const unary_op = unary->op;
    if (unary_op == ast_token_kind(TOKEN_INCREMENT) ||
        unary_op == ast_token_kind(TOKEN_DECREMENT)) {
        // These operators modify the operand and require an lvalue
        // x++ or ++x means: x = x + 1 (and similar for --)

        // The operand must be a variable (lvalue)
        if (unary->operand->type != EXPR_IDENTIFIER) {
            ir_builder_set_error(builder, "Increment/decrement requires an lvalue");
            return nullptr;
        }

        // Get the variable's current value
        IRValue* var = ir_builder_translate_expr(builder, unary->operand, symbols);
        if (!var) {
            return nullptr;
        }

        // For postfix, we need to save the old value to return it
        IRValue* return_value = nullptr;
        if (!unary->prefix) {
            // The loaded SSA value remains the old value after the store.
            return_value = var;
        }

        // Create constant 1 for increment/decrement
        IRValue* one = ir_value_create_const_int(1, IR_TYPE_I64);

        // Perform the operation: var + 1 or var - 1
        IROpcode const binop = (unary_op == ast_token_kind(TOKEN_INCREMENT)) ? IR_ADD : IR_SUB;
        IRInstruction* inst = ir_inst_create(binop, var->type);
        ir_inst_add_operand(inst, var);
        ir_inst_add_operand(inst, one);

        IRValue* new_value = ir_builder_create_temp(builder, var->type);
        inst->result = new_value;
        new_value->reg.def = inst;
        ir_block_append_inst(builder->current_block, inst);

        // Store the new value back to the variable
        // Get the symbol for storing
        ASTIdentifier const* id = &unary->operand->as.identifier;

        // Create null-terminated copy of the identifier name
        char name_buf[256];
        size_t const len = id->length < sizeof(name_buf) - 1 ? id->length : sizeof(name_buf) - 1;
        memcpy(name_buf, id->name, len);
        name_buf[len] = '\0';

        const Symbol* checked_symbol = id->checked_binding;
        IRValue* checked_slot = checked_symbol
            ? ir_builder_get_symbol_value(builder, checked_symbol) : nullptr;
        if (checked_slot &&
            !ir_capture_value_belongs_to_function(checked_slot, builder->current_function)) {
            checked_slot = nullptr;
        }

        bool stored_to_capture = false;
        if (!checked_slot && builder->current_function && builder->current_function->is_closure &&
            builder->current_function->capture_names) {
            for (size_t ci = 0; ci < builder->current_function->capture_count; ++ci) {
                if (!ir_capture_matches(builder, builder->current_function, ci, checked_symbol)) {
                    continue;
                }

                const Symbol* sym = checked_symbol;
                if (!sym) sym = symbol_table_lookup(symbols, name_buf);
                IRValue* outer_global = ir_builder_get_symbol_value(builder, sym);
                if (outer_global && outer_global->kind == IR_VALUE_GLOBAL) {
                    build_store(builder, new_value, outer_global);
                } else {
                    IRInstruction* store_inst = ir_inst_create(IR_STORE_CAPTURE, nullptr);
                    IRValue* idx_val = ir_value_create_const_int((int64_t)ci, IR_TYPE_I64);
                    ir_inst_add_operand(store_inst, idx_val);
                    ir_inst_add_operand(store_inst, new_value);
                    ir_block_append_inst(builder->current_block, store_inst);
                }
                stored_to_capture = true;
                break;
            }
        }

        if (!stored_to_capture) {
            const Symbol* sym = checked_symbol;
            if (!sym) sym = symbol_table_lookup(symbols, name_buf);
            if (sym) {
                IRValue* sym_val = ir_builder_get_symbol_value(builder, sym);
                if (sym_val) {
                    build_store(builder, new_value, sym_val);
                }
            }
        }

        // Return appropriate value
        if (unary->prefix) {
            // Prefix: return new value
            return new_value;
        }  // Postfix: return old value (already saved above)
        return return_value;
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (unary_op == ASTTokenKind::KW_AWAIT) {
        if (!builder->current_function || !builder->current_function->is_async) {
            ir_builder_set_error(builder, "Checked await requires an async function");
            return nullptr;
        }
        IRValue* task = ir_builder_translate_expr(builder, unary->operand, symbols);
        if (!task || builder->has_error) return nullptr;
        if (!task->type || task->type->kind != IR_TYPE_TASK || !task->type->task_result) {
            ir_builder_set_error(builder, "Checked await requires a Task completion type");
            return nullptr;
        }
        IRType* completion = task->type->task_result;
        IRInstruction* await = ir_inst_create(IR_AWAIT, completion);
        if (!await) {
            ir_builder_set_error(builder, "Cannot allocate checked await instruction");
            return nullptr;
        }
        // Publish the instruction before allocating its result, preserving
        // module ownership if result allocation fails.
        ir_block_append_inst(builder->current_block, await);
        ir_inst_add_operand(await, task);
        builder->current_function->has_await_points = true;
        if (completion->kind == IR_TYPE_VOID) return nullptr;
        IRValue* result = ir_builder_create_temp(builder, completion);
        if (!result) {
            ir_builder_set_error(builder, "Cannot allocate checked await result");
            return nullptr;
        }
        await->result = result;
        result->reg.def = await;
        return result;
    }
#endif

    if (IRValue* overloaded = translate_operator_call(
            builder, unary_op, unary->operand, nullptr, symbols)) {
        return ir_builder_refine_expr_result_type(builder, expr, symbols, overloaded);
    }

    IRValue* operand = ir_builder_translate_expr(builder, unary->operand, symbols);
    if (!operand) {
        return nullptr;
    }

    IROpcode const op = get_unary_opcode(unary_op);
    if (op == IR_NOP) {
        ir_builder_set_error(builder, "Invalid unary operator token=%d line=%u column=%u function=%s",
                             static_cast<int>(unary_op),
                             static_cast<unsigned>(expr->location.line),
                             static_cast<unsigned>(expr->location.column),
                             builder->current_function && builder->current_function->name
                                 ? builder->current_function->name
                                 : "<unknown>");
        return nullptr;
    }

    IRType* result_type =
        (op == IR_LOG_NOT) ? ir_type_create_primitive(IR_TYPE_I1) : operand->type;
    IRInstruction* inst = ir_inst_create(op, result_type);
    ir_inst_add_operand(inst, operand);

    IRValue* result = ir_builder_create_temp(builder, result_type);
    inst->result = result;
    result->reg.def = inst;

    ir_block_append_inst(builder->current_block, inst);
    return result;
}

static IRType* ir_builder_enum_payload_type_expr(IRBuilder* builder,
                                                 const ASTEnumVariant* variant,
                                                 const ASTEnumDecl* enum_decl,
                                                 const Type* applied_owner_type,
                                                 const ASTTypeExpr* type_expr,
                                                 const ASTStructDecl* generic_owner_decl = nullptr,
                                                 IRType* const* generic_args = nullptr,
                                                 size_t generic_arg_count = 0) {
    (void)variant;
    if (type_expr &&
        (type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE ||
         type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
        if (generic_owner_decl && generic_args) {
            for (size_t i = 0; i < generic_owner_decl->type_param_count; ++i) {
                const ASTTypeParam* param = &generic_owner_decl->type_params[i];
                if (i < generic_arg_count &&
                    param->name_length == type_expr->as.named.length &&
                    strncmp(param->name, type_expr->as.named.name, param->name_length) == 0) {
                    return generic_args[i];
                }
            }
        }
        if (enum_decl) {
        for (size_t i = 0; i < enum_decl->type_param_count; ++i) {
            const ASTTypeParam* param = &enum_decl->type_params[i];
            if (param->name_length == type_expr->as.named.length &&
                strncmp(param->name, type_expr->as.named.name, param->name_length) == 0) {
                const auto applied_args =
                    applied_owner_type &&
                            vj::TypeView(applied_owner_type).kind() == vj::TypeKindEnum::Struct
                        ? vj::TypeView(applied_owner_type).struct_applied_arguments()
                        : std::span<const Type* const>{};
                if (i < applied_args.size()) {
                    return ir_builder_ast_type_to_ir(
                        builder, const_cast<Type*>(applied_args[i]));
                }
                return ir_type_create_primitive(IR_TYPE_ANY);
            }
        }
        }
    }
    if (type_expr && type_expr->kind == AST_TYPE_APPLIED && builder && builder->symbols &&
        type_expr->as.applied.base &&
        type_expr->as.applied.base->kind == AST_TYPE_NAMED) {
        const char* base_name = type_expr->as.applied.base->as.named.name;
        size_t const base_length = type_expr->as.applied.base->as.named.length;
        char name_buffer[256];
        size_t const copy_length =
            base_length < sizeof(name_buffer) - 1 ? base_length : sizeof(name_buffer) - 1;
        memcpy(name_buffer, base_name, copy_length);
        name_buffer[copy_length] = '\0';

        const Symbol* base_symbol = symbol_table_lookup(builder->symbols, name_buffer);
        ASTStructDecl const* struct_decl = base_symbol && base_symbol->kind == SYMBOL_STRUCT
                                               ? ir_builder_get_symbol_struct_decl(base_symbol)
                                               : nullptr;
        if (!struct_decl && base_symbol && builder->module_loader && base_symbol->module_path) {
            VJModule const* owner_module = module_loader_resolve_imported_symbol_owner(
                static_cast<VJModuleLoader*>(builder->module_loader), base_symbol,
                builder->current_source_module_path, nullptr);
            SymbolTable const* owner_symbols =
                ir_module_semantic_symbols_for_lookup(builder, owner_module);
            const char* lookup_name =
                base_symbol->link_name && base_symbol->link_name[0] != '\0'
                    ? base_symbol->link_name
                    : base_symbol->name;
            const Symbol* owner_symbol = owner_symbols && lookup_name
                                       ? symbol_table_lookup(owner_symbols, lookup_name)
                                       : nullptr;
            struct_decl = owner_symbol && owner_symbol->kind == SYMBOL_STRUCT
                               ? ir_builder_get_symbol_struct_decl(owner_symbol)
                               : nullptr;
        }

        if (struct_decl) {
            IRType* specialized = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
            if (!specialized) {
                return ir_type_create_primitive(IR_TYPE_ANY);
            }
            specialized->kind = IR_TYPE_STRUCT;
            specialized->struct_type.field_count = struct_decl->field_count;
            specialized->struct_type.field_names = static_cast<char**>(
                vj_heap_calloc(struct_decl->field_count, sizeof(char*)));
            specialized->struct_type.field_types = static_cast<IRType**>(
                vj_heap_calloc(struct_decl->field_count, sizeof(IRType*)));
            if (!specialized->struct_type.field_names ||
                !specialized->struct_type.field_types) {
                return ir_type_create_primitive(IR_TYPE_ANY);
            }
            IRType** nested_args = nullptr;
            if (struct_decl->type_param_count > 0) {
                nested_args = static_cast<IRType**>(vj_heap_calloc(
                    struct_decl->type_param_count, sizeof(IRType*)));
                if (!nested_args) {
                    return ir_type_create_primitive(IR_TYPE_ANY);
                }
                for (size_t i = 0; i < struct_decl->type_param_count; ++i) {
                    if (i < type_expr->as.applied.arg_count) {
                        nested_args[i] = ir_builder_enum_payload_type_expr(
                            builder, variant, enum_decl, applied_owner_type,
                            type_expr->as.applied.type_args[i], generic_owner_decl, generic_args,
                            generic_arg_count);
                    }
                    if (!nested_args[i]) {
                        nested_args[i] = ir_type_create_primitive(IR_TYPE_ANY);
                    }
                }
            }
            for (size_t i = 0; i < struct_decl->field_count; ++i) {
                ASTStructFieldDecl const* field = &struct_decl->fields[i];
                specialized->struct_type.field_names[i] =
                    static_cast<char*>(vj_heap_alloc(field->name_length + 1));
                if (specialized->struct_type.field_names[i]) {
                    memcpy(specialized->struct_type.field_names[i], field->name,
                           field->name_length);
                    specialized->struct_type.field_names[i][field->name_length] = '\0';
                }
                specialized->struct_type.field_types[i] =
                    ir_builder_enum_payload_type_expr(builder, variant, enum_decl,
                                                      applied_owner_type, field->type_expr,
                                                      struct_decl, nested_args,
                                                      struct_decl->type_param_count);
            }
            return specialized;
        }
    }
    if (type_expr && type_expr->kind == AST_TYPE_ARRAY) {
        IRType* element_type = ir_builder_enum_payload_type_expr(
            builder, variant, enum_decl, applied_owner_type, type_expr->as.array.element_type,
            generic_owner_decl, generic_args, generic_arg_count);
        return ir_type_create_array(
            element_type ? element_type : ir_type_create_primitive(IR_TYPE_ANY),
            type_expr->as.array.size >= 0 ? (size_t)type_expr->as.array.size : 0);
    }
    IRType* resolved = ir_builder_resolve_type_expr(builder, type_expr);
    return resolved ? resolved : ir_type_create_primitive(IR_TYPE_ANY);
}

static Type* ir_builder_enum_payload_semantic_type(IRBuilder* builder,
                                                   const ASTEnumDecl* enum_decl,
                                                   const ASTTypeExpr* type_expr,
                                                   const Type* applied_owner_type) {
    if (!builder || !type_expr) return nullptr;
    if ((type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE ||
         type_expr->kind == AST_TYPE_GENERIC_PARAM) && enum_decl) {
        Type const* resolved_owner =
            applied_owner_type ? type_resolve(const_cast<Type*>(applied_owner_type)) : nullptr;
        for (size_t i = 0; i < enum_decl->type_param_count; ++i) {
            const ASTTypeParam* param = &enum_decl->type_params[i];
            if (param->name_length == type_expr->as.named.length &&
                strncmp(param->name, type_expr->as.named.name, param->name_length) == 0) {
                const auto applied_args =
                    resolved_owner &&
                            vj::TypeView(resolved_owner).kind() == vj::TypeKindEnum::Struct
                        ? vj::TypeView(resolved_owner).struct_applied_arguments()
                        : std::span<const Type* const>{};
                if (i < applied_args.size()) {
                    return const_cast<Type*>(applied_args[i]);
                }
                return nullptr;
            }
        }
    }
    if (type_expr->kind == AST_TYPE_APPLIED) {
        Type const* base = ir_builder_enum_payload_semantic_type(
            builder, enum_decl, type_expr->as.applied.base, applied_owner_type);
        if (!base) {
            if (type_expr->as.applied.base &&
                (type_expr->as.applied.base->kind == AST_TYPE_NAMED ||
                 type_expr->as.applied.base->kind == AST_TYPE_PRIMITIVE)) {
                base = ir_builder_resolve_semantic_type_name(
                    builder, builder->symbols, type_expr->as.applied.base->as.named.name,
                    type_expr->as.applied.base->as.named.length);
            }
        }
        if (!base) return nullptr;
        size_t const count = type_expr->as.applied.arg_count;
        Type** args = count > 0
                          ? static_cast<Type**>(vj_heap_calloc(count, sizeof(Type*)))
                          : nullptr;
        if (count > 0 && !args) return nullptr;
        for (size_t i = 0; i < count; ++i) {
            args[i] = ir_builder_enum_payload_semantic_type(
                builder, enum_decl, type_expr->as.applied.type_args[i], applied_owner_type);
            if (!args[i] && type_expr->as.applied.type_args[i]->kind == AST_TYPE_NAMED) {
                args[i] = ir_builder_resolve_semantic_type_name(
                    builder, builder->symbols,
                    type_expr->as.applied.type_args[i]->as.named.name,
                    type_expr->as.applied.type_args[i]->as.named.length);
            }
            if (!args[i]) {
                vj_heap_free(args);
                return nullptr;
            }
        }
        Type* result = static_cast<Type*>(vj_heap_calloc(1, sizeof(Type)));
        if (!result) {
            vj_heap_free(args);
            return nullptr;
        }
        *result = *base;
        result->flags &= ~TYPE_FLAG_GENERIC;
        result->as.structure.applied_args = args;
        result->as.structure.applied_arg_count = count;
        return result;
    }
    if (type_expr->kind == AST_TYPE_ARRAY) {
        Type* element_type = ir_builder_enum_payload_semantic_type(
            builder, enum_decl, type_expr->as.array.element_type, applied_owner_type);
        if (!element_type) return nullptr;
        Type* result = static_cast<Type*>(vj_heap_calloc(1, sizeof(Type)));
        if (!result) return nullptr;
        result->kind = TYPE_ARRAY;
        result->as.array.element_type = element_type;
        result->as.array.size = type_expr->as.array.size;
        return result;
    }
    if (type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE) {
        return ir_builder_resolve_semantic_type_name(builder, builder->symbols,
                                                     type_expr->as.named.name,
                                                     type_expr->as.named.length);
    }
    return nullptr;
}

static IRType* ir_builder_enum_payload_type(IRBuilder* builder, const ASTEnumVariant* variant,
                                            const ASTEnumDecl* enum_decl,
                                            const Type* applied_owner_type) {
    if (!variant || !variant->has_data)
        return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    const auto* owner = applied_owner_type ? type_resolve(const_cast<Type*>(applied_owner_type)) : nullptr;
    struct DeclarationSymbolsScope {
        IRBuilder* builder;
        SymbolTable* previous;
        ~DeclarationSymbolsScope() { builder->symbols = previous; }
    } declaration_scope{builder, builder->symbols};
    if (owner && owner->kind == TYPE_STRUCT && owner->as.structure.defining_module_path) {
        SymbolTable* symbols = ir_builder_get_hydrated_module_symbols(
            builder, owner->as.structure.defining_module_path);
        if (!symbols && builder->module_loader) {
            VJModule* owner_module = module_loader_get_ready_module(
                static_cast<VJModuleLoader*>(builder->module_loader),
                owner->as.structure.defining_module_path);
            symbols = ir_module_semantic_symbols_for_lookup(builder, owner_module);
            if (symbols) {
                builder->hydrated_module_symbols.emplace(
                    owner->as.structure.defining_module_path, symbols);
            }
        }
        if (!symbols) {
            const auto owner_name = vj::TypeView(owner).name();
            if (!owner_name.empty()) {
                const std::string name(owner_name);
                const Symbol* declaration = symbol_table_lookup(builder->symbols, name.c_str());
                if (declaration && !(declaration->flags & SYMBOL_FLAG_IMPORTED) &&
                    declaration->enum_decl == enum_decl && declaration->type &&
                    type_resolve(declaration->type) == owner)
                    symbols = builder->symbols;
            }
        }
        if (!symbols) {
            ir_builder_set_error(builder, "Checked enum defining module has no hydrated symbols: %s",
                                 owner->as.structure.defining_module_path);
            return nullptr;
        }
        builder->symbols = symbols;
    }
    for (const auto& entry : builder->enum_payload_cache)
        if (std::get<0>(entry)==variant && std::get<1>(entry)==owner) return std::get<2>(entry);
    if (!variant->is_struct_variant && variant->tuple_type_count==1)
        return ir_builder_enum_payload_type_expr(builder,variant,enum_decl,owner,variant->tuple_types[0]);
    const size_t count = variant->is_struct_variant ? variant->field_count : variant->tuple_type_count;
    auto* payload = static_cast<IRType*>(vj_heap_calloc(1,sizeof(IRType)));
    if (!payload) { ir_builder_set_error(builder,"Cannot allocate checked enum payload"); return nullptr; }
    payload->kind=IR_TYPE_STRUCT;
    ir_builder_track_type(builder,payload);
    if (builder->has_error) {
        bool retained=false;
        for(size_t i=0;i<builder->module->type_count;++i)
            retained |= builder->module->types[i]==payload;
        if(!retained) vj_heap_free(payload);
        return nullptr;
    }
    builder->enum_payload_cache.emplace_back(variant,owner,payload);
    payload->struct_type.field_count=count;
    if (count) {
        payload->struct_type.field_names=static_cast<char**>(vj_heap_calloc(count,sizeof(char*)));
        payload->struct_type.field_types=static_cast<IRType**>(vj_heap_calloc(count,sizeof(IRType*)));
        if (!payload->struct_type.field_names || !payload->struct_type.field_types) {
            ir_builder_set_error(builder,"Cannot allocate checked enum payload fields"); return nullptr;
        }
    }
    for (size_t i=0;i<count;++i) {
        char index_name[32]; snprintf(index_name,sizeof(index_name),"%zu",i);
        const char* name=variant->is_struct_variant ? variant->fields[i].name : index_name;
        const size_t length=variant->is_struct_variant ? variant->fields[i].name_length : strlen(index_name);
        auto* retained=static_cast<char*>(vj_heap_alloc(length+1));
        if (!retained) { ir_builder_set_error(builder,"Cannot retain checked enum payload field name"); return nullptr; }
        memcpy(retained,name,length); retained[length]='\0'; payload->struct_type.field_names[i]=retained;
        payload->struct_type.field_types[i]=ir_builder_enum_payload_type_expr(builder,variant,enum_decl,owner,
            variant->is_struct_variant ? variant->fields[i].type_expr : variant->tuple_types[i]);
        if (!payload->struct_type.field_types[i]) return nullptr;
        ir_builder_track_type(builder,payload->struct_type.field_types[i]);
    }
    return payload;
#else
    if (variant->is_struct_variant) {
        IRType* type = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
        if (!type) {
            return nullptr;
        }
        type->kind = IR_TYPE_STRUCT;
        type->struct_type.field_count = variant->field_count;
        if (variant->field_count > 0) {
            type->struct_type.field_names = static_cast<char**>(
                vj_heap_calloc(variant->field_count, sizeof(char*)));
            type->struct_type.field_types = static_cast<IRType**>(
                vj_heap_calloc(variant->field_count, sizeof(IRType*)));
            for (size_t i = 0; i < variant->field_count; ++i) {
                size_t const name_length = variant->fields[i].name_length;
                type->struct_type.field_names[i] =
                    static_cast<char*>(vj_heap_alloc(name_length + 1));
                if (type->struct_type.field_names[i]) {
                    memcpy(type->struct_type.field_names[i], variant->fields[i].name,
                           name_length);
                    type->struct_type.field_names[i][name_length] = '\0';
                }
                type->struct_type.field_types[i] = ir_builder_enum_payload_type_expr(
                    builder, variant, enum_decl, applied_owner_type,
                    variant->fields[i].type_expr);
            }
        }
        return type;
    }
    if (variant->tuple_type_count == 1) {
        return ir_builder_enum_payload_type_expr(builder, variant, enum_decl,
                                                 applied_owner_type,
                                                 variant->tuple_types[0]);
    }

    IRType* element_type = nullptr;
    for (size_t i = 0; i < variant->tuple_type_count; ++i) {
        IRType* current = ir_builder_enum_payload_type_expr(builder, variant,
                                                            enum_decl, applied_owner_type,
                                                            variant->tuple_types[i]);
        if (!current || (element_type && current->kind != element_type->kind)) {
            element_type = ir_type_create_primitive(IR_TYPE_ANY);
            break;
        }
        element_type = current;
    }
    if (!element_type) {
        element_type = ir_type_create_primitive(IR_TYPE_ANY);
    }
    return ir_type_create_array(element_type, variant->tuple_type_count);
#endif
}

static IRValue* ir_builder_translate_nested_interface_call(IRBuilder* builder, ASTExpr* expr,
                                                            ASTCallExpr* call,
                                                            ASTMemberExpr* member,
                                                            SymbolTable* symbols,
                                                            Type* interface_type,
                                                            bool discard_result) {
    interface_type = type_resolve(interface_type);
    Type const* runtime_interface_type = interface_type;
    const bool initial_is_interface =
        interface_type && vj::TypeView(interface_type).kind() == vj::TypeKindEnum::Interface;
    if (!initial_is_interface) return nullptr;
    const auto initial_interface_view = vj::TypeView(interface_type);
    const std::string_view initial_interface_name = initial_interface_view.name();
    if (initial_is_interface && !initial_interface_name.empty() &&
        initial_interface_view.interface_applied_arguments().empty()) {
        Type* canonical_interface = ir_builder_resolve_semantic_type_name(
            builder, symbols, initial_interface_name.data(), initial_interface_name.size());
        Type* resolved_canonical = canonical_interface ? type_resolve(canonical_interface) : nullptr;
        if (resolved_canonical &&
            vj::TypeView(resolved_canonical).kind() == vj::TypeKindEnum::Interface) {
            runtime_interface_type = resolved_canonical;
        }
    }
    if (!builder || !expr || !call || !member || !symbols) {
        return nullptr;
    }

    const auto interface_view = vj::TypeView(interface_type);
    const auto interface_methods = interface_view.interface_methods();
    const TypeInterfaceMethod* interface_method = nullptr;
    size_t method_index = 0;
    for (size_t i = 0; i < interface_methods.size(); ++i) {
        const TypeInterfaceMethod& candidate = interface_methods[i];
        if (candidate.name_length == member->member_length &&
            strncmp(candidate.name, member->member, member->member_length) == 0) {
            interface_method = &candidate;
            method_index = i;
            break;
        }
    }
    if (!interface_method) {
        const std::string_view interface_name = interface_view.name();
        ir_builder_set_error(builder, "Interface '%.*s' has no method '%.*s'",
                             (int)interface_name.size(), interface_name.data(),
                             (int)member->member_length, member->member);
        return nullptr;
    }

    IRValue* receiver = ir_builder_translate_expr(builder, member->object, symbols);
    if (!receiver) return nullptr;

    IRValue** interface_args = nullptr;
    if (call->arg_count > 0) {
        interface_args = static_cast<IRValue**>(
            vj_heap_alloc(call->arg_count * sizeof(IRValue*)));
        if (!interface_args) return nullptr;
        for (size_t i = 0; i < call->arg_count; ++i) {
            interface_args[i] = ir_builder_translate_expr(builder, call->arguments[i], symbols);
            if (!interface_args[i]) {
                vj_heap_free(interface_args);
                return nullptr;
            }
        }
    }

    IRType* result_type = interface_method->return_type
                              ? ir_builder_ast_type_to_ir(builder, interface_method->return_type)
                              : ir_type_create_primitive(IR_TYPE_VOID);
    auto const result_type_view = vj::IRTypeView{result_type};
    bool result_is_dynamic_abi = false;
    const bool runtime_is_interface =
        runtime_interface_type &&
        vj::TypeView(runtime_interface_type).kind() == vj::TypeKindEnum::Interface;
    if (runtime_is_interface) {
        const auto runtime_interface_methods =
            vj::TypeView(runtime_interface_type).interface_methods();
        if (method_index < runtime_interface_methods.size()) {
            Type* runtime_return = runtime_interface_methods[method_index].return_type;
        if (runtime_return && result_type &&
            (vj::TypeView(type_resolve(runtime_return)).kind() == vj::TypeKindEnum::Var ||
             (result_type_view && result_type_view.kind() == vj::IRTypeKindEnum::Any) ||
             ir_builder_interface_method_uses_generic_return(runtime_interface_type,
                                                              method_index))) {
            // The vtable still points at the generic implementation, whose
            // return ABI is tagged-any until monomorphization exists.
            result_is_dynamic_abi = true;
        }
        }
    }
    if (!result_type) {
        vj_heap_free(interface_args);
        return nullptr;
    }
    IRInstruction* interface_call = ir_inst_create(IR_CALL_INTERFACE, result_type);
    if (!interface_call) {
        vj_heap_free(interface_args);
        return nullptr;
    }
    interface_call->interface_call.interface_id = ir_value_create_const_int(
        static_cast<int64_t>(type_interface_id(runtime_interface_type)), IR_TYPE_I32);
    interface_call->interface_call.receiver = receiver;
    interface_call->interface_call.method_index = ir_value_create_const_int(
        static_cast<int64_t>(method_index), IR_TYPE_I32);
    interface_call->interface_call.args = interface_args;
    interface_call->interface_call.arg_count = call->arg_count;
    interface_call->interface_call.result_is_dynamic_abi = result_is_dynamic_abi;

    if (!discard_result && !result_type_view.is_void()) {
        IRValue* result = ir_builder_create_temp(builder, result_type);
        if (!result) {
            vj_heap_free(interface_args);
            return nullptr;
        }
        interface_call->result = result;
        result->reg.def = interface_call;
    }
    ir_block_append_inst(builder->current_block, interface_call);
    if (result_is_dynamic_abi) {
        return interface_call->result;
    }
    return ir_builder_refine_expr_result_type(builder, expr, symbols, interface_call->result);
}

static IRValue* translate_call_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    if (!builder || !expr || !symbols) return nullptr;
    ASTCallExpr* call = &expr->as.call;
    if (!call->callee) {
        ir_builder_set_error(builder, "Call expression has no callee");
        return nullptr;
    }
    bool const discard_result = builder->discard_call_result;

    // Only the outer expression-statement call should discard its result.
    // Nested calls in the callee or argument list still need their values.
    builder->discard_call_result = false;

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (call->callee->type == EXPR_MEMBER && call->callee->as.member.member_length == 6 &&
        memcmp(call->callee->as.member.member, "append", 6) == 0) {
        auto* receiver_expr = call->callee->as.member.object;
        const auto* receiver_type = type_resolve(ir_builder_get_semantic_expr_type(builder, receiver_expr, symbols));
        if (receiver_type && vj::TypeView(receiver_type).kind() == vj::TypeKindEnum::Array) {
            if (call->arg_count != 1 || !call->arguments) {
                ir_builder_set_error(builder, "Checked array append requires one argument");
                return nullptr;
            }
            auto* receiver = ir_builder_translate_expr(builder, receiver_expr, symbols);
            auto* element = ir_builder_translate_expr(builder, call->arguments[0], symbols);
            if (!receiver || !element) return nullptr;
            auto* append_type = ir_type_create_primitive(IR_TYPE_VOID);
            if (!append_type) {
                ir_builder_set_error(builder, "Cannot allocate array append result type");
                return nullptr;
            }
            auto* append = ir_inst_create(IR_ARRAY_APPEND, append_type);
            if (!append) {
                vj_heap_free(append_type);
                ir_builder_set_error(builder, "Cannot allocate checked array append");
                return nullptr;
            }
            ir_block_append_inst(builder->current_block, append);
            ir_inst_add_operand(append, receiver);
            ir_inst_add_operand(append, element);
            if (append->operand_count != 2) ir_builder_set_error(builder, "Cannot allocate array append operands");
            if (!discard_result) ir_builder_set_error(builder, "Array append has no value result");
            return nullptr;
        }
    }
#endif

    // Enum variants with payloads are constructors, not ordinary functions.
    // Preserve that distinction in IR so both bytecode and native backends see
    // the same tagged-union operation.
    if (call->callee && call->callee->type == EXPR_SCOPE_ACCESS &&
        call->callee->as.scope.object &&
        call->callee->as.scope.object->type == EXPR_IDENTIFIER) {
        ASTIdentifier const* enum_name = &call->callee->as.scope.object->as.identifier;
        char qualified_name[512];
        int const written = snprintf(
            qualified_name, sizeof(qualified_name), "%.*s::%.*s", (int)enum_name->length,
            enum_name->name, (int)call->callee->as.scope.name_length, call->callee->as.scope.name);
        Symbol const* variant_sym = written > 0 && (size_t)written < sizeof(qualified_name)
                                        ? symbol_table_lookup(symbols, qualified_name)
                                        : nullptr;
        ASTEnumVariant const* variant = variant_sym && variant_sym->kind == SYMBOL_ENUM_MEMBER
                                            ? variant_sym->enum_variant
                                            : nullptr;
        if (variant && variant->has_data) {
            IRValue** args = nullptr;
            if (call->arg_count > 0) {
                args = static_cast<IRValue**>(
                    vj_heap_calloc(call->arg_count, sizeof(IRValue*)));
                if (!args) {
                    ir_builder_set_error(builder, "Unable to allocate enum constructor arguments");
                    return nullptr;
                }
                for (size_t i = 0; i < call->arg_count; ++i) {
                    args[i] = ir_builder_translate_expr(builder, call->arguments[i], symbols);
                    if (!args[i]) {
                        vj_heap_free(args);
                        return nullptr;
                    }
                }
            }

            Type* variant_result_semantic_type = variant_sym->type;
            if (variant_result_semantic_type && vj::TypeView(variant_result_semantic_type).as_function())
                variant_result_semantic_type = type_function_return(variant_result_semantic_type);
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (expr->inferred_type) variant_result_semantic_type = expr->inferred_type;
#endif
            IRValue* payload = nullptr;
            IRType* payload_type = ir_builder_enum_payload_type(builder, variant,
                variant_sym->enum_decl, variant_result_semantic_type);
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (!payload_type) { vj_heap_free(args); return nullptr; }
            if (variant->is_struct_variant || variant->tuple_type_count != 1) {
                auto* init = ir_inst_create(IR_RECORD_INIT,payload_type);
                if (!init) { vj_heap_free(args); return nullptr; }
                ir_block_append_inst(builder->current_block,init);
                if (payload_type->struct_type.field_count != call->arg_count) {
                    ir_builder_set_error(builder,"Checked enum payload arity mismatch"); vj_heap_free(args); return nullptr;
                }
                payload=ir_builder_create_temp(builder,payload_type);
                if (!payload) { vj_heap_free(args); return nullptr; }
                init->result=payload; payload->reg.def=init;
                for(size_t i=0;i<call->arg_count;++i) ir_inst_add_operand(init,args[i]);
            } else if (call->arg_count==1) payload=args[0];
#else
            if (variant->is_struct_variant) {
                auto const payload_type_view = vj::IRTypeView{payload_type};
                if (payload_type_view.is_struct() &&
                    !payload_type_view.struct_fields().empty()) {
                    for (size_t i = 0; i < call->arg_count && i < variant->field_count; ++i) {
                        if (args[i] && args[i]->type) {
                            // Field replacement is construction-time mutation; the view above
                            // limits the layout read to a typed boundary.
                            payload_type->struct_type.field_types[i] = args[i]->type;
                        }
                    }
                }
                IRInstruction* new_inst = ir_inst_create(IR_STRUCT_NEW, payload_type);
                payload = ir_builder_create_temp(builder, payload_type);
                new_inst->result = payload;
                payload->reg.def = new_inst;
                ir_block_append_inst(builder->current_block, new_inst);
                for (size_t i = 0; i < call->arg_count; ++i) {
                    IRInstruction* set_inst =
                        ir_inst_create(IR_STRUCT_SET, ir_type_create_primitive(IR_TYPE_VOID));
                    ir_inst_add_operand(set_inst, payload);
                    ir_inst_add_operand(set_inst,
                                        ir_value_create_const_int((int64_t)i, IR_TYPE_I64));
                    ir_inst_add_operand(set_inst, args[i]);
                    ir_block_append_inst(builder->current_block, set_inst);
                }
            } else if (call->arg_count == 1) {
                payload = args[0];
            } else if (call->arg_count > 1) {
                IRInstruction* new_inst = ir_inst_create(IR_ARRAY_NEW, payload_type);
                payload = ir_builder_create_temp(builder, payload_type);
                new_inst->result = payload;
                payload->reg.def = new_inst;
                ir_inst_add_operand(
                    new_inst,
                    ir_value_create_const_int((int64_t)call->arg_count, IR_TYPE_I64));
                ir_block_append_inst(builder->current_block, new_inst);
                for (size_t i = 0; i < call->arg_count; ++i) {
                    IRInstruction* set_inst =
                        ir_inst_create(IR_ARRAY_SET, ir_type_create_primitive(IR_TYPE_VOID));
                    ir_inst_add_operand(set_inst, payload);
                    ir_inst_add_operand(set_inst,
                                        ir_value_create_const_int((int64_t)i, IR_TYPE_I64));
                    ir_inst_add_operand(set_inst, args[i]);
                    ir_block_append_inst(builder->current_block, set_inst);
                }
            }

#endif
            IRType* result_type = variant_result_semantic_type
                                      ? ir_builder_ast_type_to_ir(builder,
                                                                   variant_result_semantic_type)
                                      : ir_type_create_primitive(IR_TYPE_STRUCT);
            IRInstruction* variant_inst = ir_inst_create(IR_VARIANT_NEW, result_type);
            IRValue* result = ir_builder_create_temp(builder, result_type);
            variant_inst->result = result;
            result->reg.def = variant_inst;
            ir_inst_add_operand(
                variant_inst,
                ir_value_create_const_int((int64_t)variant_sym->enum_discriminant, IR_TYPE_I64));
            if (payload) {
                ir_inst_add_operand(variant_inst, payload);
            }
            ir_block_append_inst(builder->current_block, variant_inst);
            vj_heap_free(args);
            return result;
        }
    }

    if ((ir_builder_is_identifier_named(call->callee, "_array_get_at") ||
         ir_builder_is_identifier_named(call->callee, "_array_get")) &&
        call->arg_count == 2 && call->arguments[0] && call->arguments[1]) {
        IRValue* array = ir_builder_translate_expr(builder, call->arguments[0], symbols);
        if (!array) {
            return nullptr;
        }

        IRValue* idx = ir_builder_translate_expr(builder, call->arguments[1], symbols);
        if (!idx) {
            return nullptr;
        }

        IRType* elem_type = ir_type_create_primitive(IR_TYPE_I64);
        auto const array_type_view = vj::IRTypeView{array->type};
        if (auto const array_element_view = array_type_view.array_element_type()) {
            elem_type = const_cast<IRType*>(array_element_view.raw());
        } else if (auto const pointee_view = array_type_view.pointee_type()) {
            elem_type = const_cast<IRType*>(pointee_view.raw());
        }

        IRInstruction* inst = ir_inst_create(IR_ARRAY_GET, elem_type);
        IRValue* result = ir_builder_create_temp(builder, elem_type);
        inst->result = result;
        result->reg.def = inst;
        ir_inst_add_operand(inst, array);
        ir_inst_add_operand(inst, idx);
        ir_block_append_inst(builder->current_block, inst);
        return result;
    }

    if (ir_builder_is_identifier_named(call->callee, "len") && call->arg_count == 1 &&
        call->arguments[0]) {
        IRValue* value = ir_builder_translate_expr(builder, call->arguments[0], symbols);
        auto const value_type_view = vj::IRValueView{value}.type();
        auto const value_element_type_view = value_type_view.array_element_type();
        bool const dynamic_array =
            value_type_view &&
            (value_type_view.kind() == vj::IRTypeKindEnum::Any ||
             (value_type_view.is_array() && value_element_type_view &&
              value_element_type_view.kind() == vj::IRTypeKindEnum::Any));
        if (dynamic_array) {
            const Symbol* length_sym = symbol_table_lookup(symbols, "_json_array_length_value");
            if (!length_sym || length_sym->kind != SYMBOL_FUNCTION) {
                ir_builder_set_error(builder, "JSON dynamic array length runtime contract is unavailable");
                return nullptr;
            }
            IRValue* length_fn = ir_builder_make_function_ref_from_symbol(
                builder, symbols, length_sym, nullptr, "_json_array_length_value");
            if (!length_fn) {
                return nullptr;
            }
            IRValue* args[1] = {value};
            return build_call(builder, length_fn, args, 1, false);
        }
    }

    // Dynamic dispatch must retain each argument's call-site type. Lowering through the
    // std.dispatch VJ wrapper would first erase those types to `any`, which is incompatible
    // with the native callback ABI for typed strings, structs, and function values.
    if (const char* intrinsic = ir_builder_std_dispatch_intrinsic(symbols, call->callee)) {
        const Symbol* builtin = symbol_table_lookup(symbols, intrinsic);
        if (!builtin || builtin->kind != SYMBOL_FUNCTION ||
            !symbol_has_flags(builtin, SYMBOL_FLAG_BUILTIN)) {
            ir_builder_set_error(builder, "Dynamic dispatch runtime contract is unavailable: %s",
                                 intrinsic);
            return nullptr;
        }

        IRValue* function =
            ir_builder_make_function_ref_from_symbol(builder, symbols, builtin, nullptr, intrinsic);
        if (!function) {
            ir_builder_set_error(builder, "Unable to resolve dynamic dispatch intrinsic: %s",
                                 intrinsic);
            return nullptr;
        }

        IRValue** args = nullptr;
        if (call->arg_count > 0) {
            args = static_cast<IRValue**>(vj_heap_alloc(call->arg_count * sizeof(IRValue*)));
            if (!args) {
                ir_builder_set_error(builder, "Unable to allocate dynamic dispatch arguments");
                return nullptr;
            }
            for (size_t i = 0; i < call->arg_count; ++i) {
                args[i] = ir_builder_translate_expr(builder, call->arguments[i], symbols);
                if (!args[i]) {
                    vj_heap_free(args);
                    return nullptr;
                }
            }
        }

        IRValue* result = build_call(builder, function, args, call->arg_count, discard_result);
        vj_heap_free(args);
        return result;
    }

    if (call->callee->type == EXPR_IDENTIFIER) {
        char callee_name[256];
        size_t callee_len = call->callee->as.identifier.length;
        if (callee_len >= sizeof(callee_name)) {
            callee_len = sizeof(callee_name) - 1;
        }
        memcpy(callee_name, call->callee->as.identifier.name, callee_len);
        callee_name[callee_len] = '\0';

        const Symbol* callee_sym = symbol_table_lookup(symbols, callee_name);
        if (!callee_sym) {
            Scope const* global_scope = symbol_table_global_scope(symbols);
            if (global_scope) {
                callee_sym = symbol_table_lookup_in_scope(global_scope, callee_name);
            }
        }

        if (callee_sym && callee_sym->kind == SYMBOL_FUNCTION && callee_sym->overload_next) {
            callee_sym = call->checked_target;
            if (!callee_sym) {
                ir_builder_set_error(builder, "Overloaded call has no checked semantic target: %s",
                                     callee_name);
                return nullptr;
            }
        }

        bool const is_same_module_sibling = (callee_sym != nullptr) &&
                                            callee_sym->kind == SYMBOL_FUNCTION &&
                                            !symbol_has_flags(callee_sym, SYMBOL_FLAG_BUILTIN) &&
                                            !symbol_has_flags(callee_sym, SYMBOL_FLAG_IMPORTED) &&
                                            (builder->current_source_module_path != nullptr) &&
                                            builder->current_source_module_path[0] != '\0';

        if (is_same_module_sibling) {
            return ir_builder_translate_module_sibling_call(builder, call, symbols, callee_name,
                                                            callee_sym, discard_result);
        }
    }

    // Check if this is a method call: obj.method(args)
    if (call->callee->type == EXPR_MEMBER) {
        ASTMemberExpr* member = &call->callee->as.member;

        if (member->object && member->object->type != EXPR_IDENTIFIER) {
            Type* nested_object_type = ir_builder_get_semantic_expr_type(
                builder, member->object, symbols);
            nested_object_type = nested_object_type ? type_resolve(nested_object_type) : nullptr;
            if (nested_object_type &&
                vj::TypeView(nested_object_type).kind() == vj::TypeKindEnum::Interface) {
                return ir_builder_translate_nested_interface_call(
                    builder, expr, call, member, symbols, nested_object_type, discard_result);
            }
        }

        // Try to resolve the struct type and method
        if (member->object && member->object->type == EXPR_IDENTIFIER) {
            ASTIdentifier const* obj_ident = &member->object->as.identifier;
            char obj_name[256];
            size_t const on_len =
                obj_ident->length < sizeof(obj_name) - 1 ? obj_ident->length : sizeof(obj_name) - 1;
            memcpy(obj_name, obj_ident->name, on_len);
            obj_name[on_len] = '\0';

            // Look up the object's symbol to get its type
            const Symbol* obj_sym = symbol_table_lookup(symbols, obj_name);

            // Check if object is a module namespace (import as) or a
            // builtin type that doubles as a module name (e.g., "string")
            bool is_module_access = ((obj_sym != nullptr) && obj_sym->kind == SYMBOL_MODULE);
            if (!is_module_access && obj_sym) {
                // Check if _objname_member exists as a builtin function
                char probe_name[256];
                char probe_member[256];
                size_t const pml = member->member_length < sizeof(probe_member) - 1
                                       ? member->member_length
                                       : sizeof(probe_member) - 1;
                memcpy(probe_member, member->member, pml);
                probe_member[pml] = '\0';
                snprintf(probe_name, sizeof(probe_name), "_%s_%s", obj_name, probe_member);
                Symbol const* probe = symbol_table_lookup(symbols, probe_name);
                if (probe && probe->kind == SYMBOL_FUNCTION) {
                    is_module_access = true;
                }
            }
            if (is_module_access) {
                // Module namespace access: net.listen() -> need to find listen in the module
                char member_name[256];
                size_t const mem_len = member->member_length < sizeof(member_name) - 1
                                           ? member->member_length
                                           : sizeof(member_name) - 1;
                memcpy(member_name, member->member, mem_len);
                member_name[mem_len] = '\0';

                // Determine the ORIGINAL module name for _module_func lookup.
                // For aliases (e.g., import std.math as m), obj_name is "m"
                // but we need "math" to find _math_sqrt.
                const char* mod_name = obj_name;
                char real_mod_name[256];
                char qualified_name[512];
                int const qualified_written = snprintf(qualified_name, sizeof(qualified_name),
                                                       "%s::%s", obj_name, member_name);
                const Symbol* qualified_func_sym = nullptr;
                if (qualified_written > 0 && (size_t)qualified_written < sizeof(qualified_name)) {
                    qualified_func_sym = symbol_table_lookup(symbols, qualified_name);
                }
                const bool builtin_module_namespace =
                    obj_sym && symbol_has_flags(obj_sym, SYMBOL_FLAG_BUILTIN);
                VJModule const* module_ref = builtin_module_namespace
                                                  ? nullptr
                                                  : ir_resolve_module_symbol_module(builder, obj_sym);
                if (module_ref) {
                    VJModule const* mod_ref = module_ref;
                    size_t const rn_len = mod_ref->name_length < sizeof(real_mod_name) - 1
                                              ? mod_ref->name_length
                                              : sizeof(real_mod_name) - 1;
                    memcpy(real_mod_name, mod_ref->name, rn_len);
                    real_mod_name[rn_len] = '\0';
                    mod_name = real_mod_name;
                } else if (obj_sym && obj_sym->module_path) {
                    const char* last_dot = strrchr(obj_sym->module_path, '.');
                    const char* seg = last_dot ? last_dot + 1 : obj_sym->module_path;
                    strncpy(real_mod_name, seg, sizeof(real_mod_name) - 1);
                    real_mod_name[sizeof(real_mod_name) - 1] = '\0';
                    mod_name = real_mod_name;
                }

                VJModule const* raw_module_ref =
                    (obj_sym && obj_sym->kind == SYMBOL_MODULE && obj_sym->module)
                        ? obj_sym->module
                        : nullptr;
                VJModule const* cached_module_ref =
                    (obj_sym && obj_sym->module_path && builder && builder->module_loader)
                        ? module_loader_get_cached((VJModuleLoader*)builder->module_loader,
                                                   obj_sym->module_path)
                        : nullptr;
                bool const module_symbol_is_errored =
                    ((raw_module_ref != nullptr) &&
                     raw_module_ref->status == MODULE_STATUS_ERROR) ||
                    ((cached_module_ref != nullptr) &&
                     cached_module_ref->status == MODULE_STATUS_ERROR);
                if (!module_ref && module_symbol_is_errored && builder && builder->module_loader) {
                    const char* loader_error =
                        module_loader_get_error((VJModuleLoader*)builder->module_loader);
                    if (loader_error && loader_error[0] != '\0') {
                        ir_builder_set_error(builder,
                                             "Cannot resolve module member function reference %s.%s: %s",
                                             obj_name, member_name, loader_error);
                        return nullptr;
                    }
                }

                // Try to look up the native function
                // For net.listen, the native function is _net_listen
                char native_name[256];
                const Symbol* func_sym = qualified_func_sym;
                Symbol resolved_member_view = {};
                // An imported module's public VJ function must win over the
                // compiler builtin with the same subsystem prefix.  For
                // example, std.task.state is a typed VJ wrapper around
                // _task_state; resolving the native name first silently
                // discards the wrapper's enum conversion.
                if ((!func_sym || func_sym->kind != SYMBOL_FUNCTION) && obj_sym &&
                    obj_sym->kind == SYMBOL_MODULE) {
                    func_sym = ir_resolve_module_member_symbol(builder, obj_sym, member_name,
                                                               symbols,
                                                               &resolved_member_view);
                }
                if (!func_sym || func_sym->kind != SYMBOL_FUNCTION) {
                    snprintf(native_name, sizeof(native_name), "_%s_%s", mod_name, member_name);
                    func_sym = symbol_table_lookup(symbols, native_name);
                }

                // If not found with module prefix, try just underscore prefix
                if (!func_sym || func_sym->kind != SYMBOL_FUNCTION) {
                    snprintf(native_name, sizeof(native_name), "_%s", member_name);
                    func_sym = symbol_table_lookup(symbols, native_name);
                }

                if (!func_sym || func_sym->kind != SYMBOL_FUNCTION) {
                    func_sym = ir_resolve_module_member_symbol(builder, obj_sym, member_name,
                                                               symbols,
                                                               &resolved_member_view);
                }

                if (func_sym && func_sym->kind == SYMBOL_FUNCTION) {
                    const char* module_origin = ir_function_symbol_origin(
                        builder, symbols, func_sym, ir_module_symbol_origin(builder, obj_sym));
                    Symbol imported_view = ir_make_imported_function_symbol_view(func_sym, module_origin);
                    if (imported_view.flags & SYMBOL_FLAG_IMPORTED) {
                        ImportedFuncContext import_ctx = {builder, symbols, builder->module_loader};
                        (void)ir_compile_imported_func_once(&imported_view, &import_ctx);
                    }
                    IRValue* func_ref =
                        ir_builder_make_function_ref_from_symbol(builder, symbols, &imported_view,
                                                                 module_origin, member_name);
                    if (!func_ref) {
                        return nullptr;
                    }

                    // Translate arguments (no implicit 'this' for module functions)
                    IRValue** args = nullptr;
                    if (call->arg_count > 0) {
                        args = static_cast<IRValue**>(vj_heap_alloc(call->arg_count * sizeof(IRValue*)));
                        for (size_t i = 0; i < call->arg_count; i++) {
                            args[i] =
                                ir_builder_translate_expr(builder, call->arguments[i], symbols);
                            if (!args[i]) {
                                if (!builder->has_error) {
                                    ir_builder_set_error(
                                        builder,
                                        "Failed to translate module call argument %zu for %s.%s",
                                        i, obj_name, member_name);
                                }
                                vj_heap_free(args);
                                return nullptr;
                            }
                        }
                    }

                    IRValue* result =
                        build_call(builder, func_ref, args, call->arg_count, discard_result);
                    vj_heap_free(args);
                    return ir_builder_refine_expr_result_type(builder, expr, symbols, result);
                }
                const char* loader_error = nullptr;
                if (builder->module_loader) {
                    loader_error = module_loader_get_error((VJModuleLoader*)builder->module_loader);
                }
                if (loader_error && loader_error[0] != '\0') {
                    ir_builder_set_error(builder,
                                         "Failed to resolve module member function %s.%s: %s",
                                         obj_name, member_name, loader_error);
                } else {
                    ir_builder_set_error(builder, "Undefined module member function: %s.%s",
                                         obj_name, member_name);
                }
                return nullptr;
            }

            Type* method_object_type = obj_sym ? obj_sym->type : nullptr;
            Type* semantic_method_object_type =
                ir_builder_get_semantic_expr_type(builder, member->object, symbols);
            if (semantic_method_object_type) {
                method_object_type = semantic_method_object_type;
            }
            ASTVarDecl const* object_decl = obj_sym && obj_sym->kind == SYMBOL_VARIABLE
                                                ? ir_builder_get_symbol_variable_decl(obj_sym)
                                                : nullptr;
            if (object_decl) {
                Type* declared_object_type = nullptr;
                if (object_decl->type_expr &&
                    object_decl->type_expr->kind == AST_TYPE_NAMED) {
                    declared_object_type = ir_builder_resolve_semantic_type_name(
                        builder, symbols, object_decl->type_expr->as.named.name,
                        object_decl->type_expr->as.named.length);
                } else if (object_decl->type_expr &&
                           object_decl->type_expr->kind == AST_TYPE_APPLIED &&
                           object_decl->type_expr->as.applied.base &&
                           object_decl->type_expr->as.applied.base->kind == AST_TYPE_NAMED) {
                    declared_object_type = ir_builder_resolve_semantic_type_expr(
                        builder, symbols, object_decl->type_expr);
                } else if (object_decl->type_name && object_decl->type_name_length > 0) {
                    declared_object_type = ir_builder_resolve_semantic_type_name(
                        builder, symbols, object_decl->type_name,
                        object_decl->type_name_length);
                }
                Type const* resolved_declared_object_type = type_resolve(declared_object_type);
                if (resolved_declared_object_type &&
                    vj::TypeView(resolved_declared_object_type).kind() !=
                        vj::TypeKindEnum::Any &&
                    vj::TypeView(resolved_declared_object_type).kind() !=
                        vj::TypeKindEnum::Unknown) {
                    method_object_type = declared_object_type;
                }
            }
            if (object_decl) {
                Type* alias_target = object_decl
                                         ? ir_builder_resolve_imported_alias_target_type(
                                               builder, symbols, object_decl->type_expr)
                                         : nullptr;
                if (alias_target) {
                    method_object_type = alias_target;
                }
            }
            method_object_type =
                ir_builder_enrich_struct_type_metadata(builder, symbols, method_object_type);
            if (method_object_type) {
                // NOLINTNEXTLINE(misc-const-correctness): metadata enrichment requires a mutable Type*.
                Type* resolved_method_object_type = type_resolve(method_object_type);

                // The unspecialized body stores constrained generic parameters
                // using the dynamic ABI. Recover the declared interface owner
                // from the AST so the member call is emitted as interface
                // dispatch instead of a dynamic function-value call.
                if (resolved_method_object_type &&
                    vj::TypeView(resolved_method_object_type).kind() ==
                        vj::TypeKindEnum::Var &&
                    builder->current_ast_function && member->object &&
                    member->object->type == EXPR_IDENTIFIER) {
                    const char* method_type_var_name =
                        vj::TypeView(resolved_method_object_type).var_name();
                    for (size_t type_index = 0;
                         type_index < builder->current_ast_function->type_param_count;
                         ++type_index) {
                        const ASTTypeParam* type_param =
                            &builder->current_ast_function->type_params[type_index];
                        if (!type_param->constraint ||
                            !method_type_var_name ||
                            memcmp(type_param->name, method_type_var_name,
                                   type_param->name_length) != 0) {
                            continue;
                        }
                        Type* constraint = nullptr;
                        if (type_param->constraint->kind == AST_TYPE_NAMED) {
                            constraint = ir_builder_resolve_semantic_type_name(
                                builder, symbols, type_param->constraint->as.named.name,
                                type_param->constraint->as.named.length);
                        } else if (type_param->constraint->kind == AST_TYPE_UNION) {
                            for (size_t variant_index = 0;
                                 variant_index < type_param->constraint->as.union_type.member_count;
                                 ++variant_index) {
                                const ASTTypeExpr* variant =
                                    type_param->constraint->as.union_type.members[variant_index];
                                if (!variant || variant->kind != AST_TYPE_NAMED) continue;
                                Type* candidate = ir_builder_resolve_semantic_type_name(
                                    builder, symbols, variant->as.named.name,
                                    variant->as.named.length);
                                Type* resolved_candidate = candidate ? type_resolve(candidate) : nullptr;
                                if (!resolved_candidate ||
                                    vj::TypeView(resolved_candidate).kind() !=
                                        vj::TypeKindEnum::Interface) {
                                    continue;
                                }
                                for (const TypeInterfaceMethod& method :
                                     vj::TypeView(resolved_candidate).interface_methods()) {
                                    if (method.name_length == member->member_length &&
                                        strncmp(method.name, member->member,
                                                member->member_length) == 0) {
                                        constraint = candidate;
                                        break;
                                    }
                                }
                                if (constraint) break;
                            }
                        }
                        if (constraint) {
                            method_object_type = constraint;
                            resolved_method_object_type = type_resolve(constraint);
                        }
                        break;
                    }
                }
                const TypeAlias* method_alias = resolved_method_object_type
                                                    ? vj::TypeView(resolved_method_object_type).as_alias()
                                                    : nullptr;
                Type const* interface_type = resolved_method_object_type;
                if (method_alias && method_alias->aliased_type) {
                    interface_type = type_resolve(method_alias->aliased_type);
                }
                const bool is_interface =
                    interface_type &&
                    vj::TypeView(interface_type).kind() == vj::TypeKindEnum::Interface;
                if (is_interface) {
                    const auto interface_view = vj::TypeView(interface_type);
                    Type const* runtime_interface_type = interface_type;
                    const std::string_view interface_name = interface_view.name();
                    if (!interface_name.empty() &&
                        interface_view.interface_applied_arguments().empty()) {
                        Type* canonical_interface = ir_builder_resolve_semantic_type_name(
                            builder, symbols, interface_name.data(), interface_name.size());
                        Type* resolved_canonical =
                            canonical_interface ? type_resolve(canonical_interface) : nullptr;
                        if (resolved_canonical &&
                            vj::TypeView(resolved_canonical).kind() ==
                                vj::TypeKindEnum::Interface) {
                            runtime_interface_type = resolved_canonical;
                        }
                    }
                    const TypeInterfaceMethod* interface_method = nullptr;
                    size_t method_index = 0;
                    for (size_t i = 0; i < interface_view.interface_methods().size(); ++i) {
                        const TypeInterfaceMethod& candidate =
                            interface_view.interface_methods()[i];
                        if (candidate.name_length == member->member_length &&
                            strncmp(candidate.name, member->member,
                                    member->member_length) == 0) {
                            interface_method = &candidate;
                            method_index = i;
                            break;
                        }
                    }
                    if (!interface_method) {
                        ir_builder_set_error(builder, "Interface '%.*s' has no method '%.*s'",
                                             (int)interface_name.size(), interface_name.data(),
                                             (int)member->member_length, member->member);
                        return nullptr;
                    }

                    IRValue* receiver =
                        ir_builder_translate_expr(builder, member->object, symbols);
                    if (!receiver) return nullptr;

                    IRValue** interface_args = nullptr;
                    if (call->arg_count > 0) {
                        interface_args = static_cast<IRValue**>(
                            vj_heap_alloc(call->arg_count * sizeof(IRValue*)));
                        if (!interface_args) return nullptr;
                        for (size_t i = 0; i < call->arg_count; ++i) {
                            interface_args[i] = ir_builder_translate_expr(
                                builder, call->arguments[i], symbols);
                            if (!interface_args[i]) {
                                vj_heap_free(interface_args);
                                return nullptr;
                            }
                        }
                    }

                    IRType* result_type = interface_method->return_type
                                               ? ir_builder_ast_type_to_ir(
                                                     builder, interface_method->return_type)
                                               : ir_type_create_primitive(IR_TYPE_VOID);
                    auto const result_type_view = vj::IRTypeView{result_type};
                    bool concrete_receiver_has_static_abi = false;
                    if (object_decl && object_decl->initializer &&
                        object_decl->initializer->type == EXPR_STRUCT) {
                        Type* concrete_type = ir_builder_get_semantic_expr_type(
                            builder, object_decl->initializer, symbols);
                        Type const* resolved_concrete_type =
                            concrete_type ? type_resolve(concrete_type) : nullptr;
                        const bool concrete_is_struct =
                            resolved_concrete_type &&
                            vj::TypeView(resolved_concrete_type).kind() ==
                                vj::TypeKindEnum::Struct;
                        if (concrete_is_struct) {
                            const auto concrete_view = vj::TypeView(resolved_concrete_type);
                            concrete_receiver_has_static_abi =
                                concrete_view.struct_type_parameters().empty() &&
                                concrete_view.struct_applied_arguments().empty();
                        }
                    }
                    bool result_is_dynamic_abi = false;
                    const bool runtime_is_interface =
                        runtime_interface_type &&
                        vj::TypeView(runtime_interface_type).kind() ==
                            vj::TypeKindEnum::Interface;
                    if (runtime_is_interface) {
                        const auto runtime_methods =
                            vj::TypeView(runtime_interface_type).interface_methods();
                        if (method_index < runtime_methods.size()) {
                            Type* runtime_return = runtime_methods[method_index].return_type;
                            if (runtime_return && result_type &&
                                (vj::TypeView(type_resolve(runtime_return)).kind() ==
                                     vj::TypeKindEnum::Var ||
                                 (result_type_view &&
                                  result_type_view.kind() == vj::IRTypeKindEnum::Any) ||
                                 ir_builder_interface_method_uses_generic_return(
                                     runtime_interface_type, method_index)) &&
                                !concrete_receiver_has_static_abi) {
                                // Keep the call result in the generic implementation's
                                // tagged-any ABI until a specialized vtable entry exists.
                                result_is_dynamic_abi = true;
                            }
                        }
                    }
                    if (!result_type) {
                        vj_heap_free(interface_args);
                        return nullptr;
                    }
                    IRInstruction* interface_call = ir_inst_create(IR_CALL_INTERFACE, result_type);
                    if (!interface_call) {
                        vj_heap_free(interface_args);
                        return nullptr;
                    }
                    interface_call->interface_call.interface_id = ir_value_create_const_int(
                        static_cast<int64_t>(type_interface_id(runtime_interface_type)), IR_TYPE_I32);
                    interface_call->interface_call.receiver = receiver;
                    interface_call->interface_call.method_index = ir_value_create_const_int(
                        static_cast<int64_t>(method_index), IR_TYPE_I32);
                    interface_call->interface_call.args = interface_args;
                    interface_call->interface_call.arg_count = call->arg_count;
                    interface_call->interface_call.result_is_dynamic_abi = result_is_dynamic_abi;

                    if (!discard_result && !vj::IRTypeView{result_type}.is_void()) {
                        IRValue* result = ir_builder_create_temp(builder, result_type);
                        if (!result) {
                            vj_heap_free(interface_args);
                            return nullptr;
                        }
                        interface_call->result = result;
                        result->reg.def = interface_call;
                    }
                    ir_block_append_inst(builder->current_block, interface_call);
                    if (result_is_dynamic_abi) {
                        return interface_call->result;
                    }
                    if (concrete_receiver_has_static_abi) {
                        return interface_call->result;
                    }
                    return ir_builder_refine_expr_result_type(
                        builder, expr, symbols, interface_call->result);
                }
                const char* struct_type_name = nullptr;
                if (method_object_type) {
                    const auto method_type_view = vj::TypeView(method_object_type);
                    if (method_type_view.kind() == vj::TypeKindEnum::Struct) {
                        const auto method_name = method_type_view.name();
                        struct_type_name = method_name.empty() ? nullptr : method_name.data();
                    } else if (method_type_view.kind() == vj::TypeKindEnum::Alias) {
                        Type* aliased_type = method_type_view.alias_target();
                        Type* resolved_aliased_type = aliased_type ? type_resolve(aliased_type) : nullptr;
                        if (resolved_aliased_type &&
                            vj::TypeView(resolved_aliased_type).kind() ==
                                vj::TypeKindEnum::Struct) {
                            const auto aliased_name = vj::TypeView(resolved_aliased_type).name();
                            struct_type_name = aliased_name.empty() ? nullptr : aliased_name.data();
                        }
                    }
                }

                if (struct_type_name) {
                    // Build qualified method name: StructName::method_name
                    char qualified_name[512];
                    snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", struct_type_name,
                             (int)member->member_length, member->member);

                    // Look up method as qualified symbol
                    const Symbol* method_sym = symbol_table_lookup(symbols, qualified_name);
                    const char* imported_alias_module_path = nullptr;
                    if (!method_sym && object_decl) {
                        method_sym = ir_builder_resolve_imported_alias_member_symbol(
                            builder, symbols, object_decl->type_expr, member->member,
                            member->member_length,
                            &imported_alias_module_path);
                    }
                    if (method_sym && method_sym->kind == SYMBOL_FUNCTION) {
                        char linked_name[1024];
                        const char* method_module_path = nullptr;
                        if (method_sym->module_path && method_sym->module_path[0] != '\0') {
                            method_module_path = method_sym->module_path;
                        } else if (imported_alias_module_path) {
                            method_module_path = imported_alias_module_path;
                        } else {
                            method_module_path = builder->current_source_module_path;
                        }
                        const char* callable_name = ir_builder_format_function_link_name(
                            builder, method_module_path, qualified_name,
                            linked_name, sizeof(linked_name));
                        if (!callable_name) return nullptr;
                        // Found the method - look up its IR function or create a reference
                        IRFunction const* method_func = nullptr;
                        for (IRFunction const* fn = builder->module->first_function; fn;
                             fn = fn->next) {
                            if (fn->name && strcmp(fn->name, callable_name) == 0) {
                                method_func = fn;
                                break;
                            }
                        }

                        // Create function reference (from compiled function or by name)
                        IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                        func_ref->kind = IR_VALUE_FUNCTION;
                        if (method_func) {
                            func_ref->type = method_func->type;
                        } else {
                            // Method body wasn't compiled — create default function type
                            IRType* ret_type = ir_type_create_primitive(IR_TYPE_I64);
                            if (method_sym->type && type_is_function(method_sym->type)) {
                                Type* ret = type_function_return(method_sym->type);
                                if (ret) {
                                    ret_type = ir_builder_ast_type_to_ir(builder, ret);
                                }
                            }
                            func_ref->type = ir_type_create_function(ret_type, nullptr, 0);
                        }
                        func_ref->name = vj_heap_strdup(callable_name);

                        // Translate receiver as implicit `this` (args[0])
                        IRValue* receiver =
                            ir_builder_translate_expr(builder, member->object, symbols);
                        if (!receiver) {
                            return nullptr;
                        }

                        // Build args: [this, explicit args plus materialized defaults].
                        ASTFuncDecl const* method_decl =
                            ir_builder_resolve_call_function_decl(builder, symbols, method_sym);
                        ASTParam* method_params = method_decl ? method_decl->params : nullptr;
                        size_t method_param_count = method_decl ? method_decl->param_count : 0;
                        if (method_decl && method_param_count > 0 && method_params &&
                            method_params[0].name && method_params[0].name_length == 4 &&
                            memcmp(method_params[0].name, "self", 4) == 0) {
                            method_params++;
                            method_param_count--;
                        }
                        IRValue** explicit_args = nullptr;
                        size_t explicit_arg_count = 0;
    if (!ir_builder_translate_call_arguments(
                                builder, call, symbols, method_params, method_param_count,
                                method_decl ? method_decl->is_variadic : false, nullptr,
                                &explicit_args,
                                &explicit_arg_count)) {
                            return nullptr;
                        }
                        size_t const total_args = 1 + explicit_arg_count;
                        IRValue** args =
                            static_cast<IRValue**>(vj_heap_alloc(total_args * sizeof(IRValue*)));
                        if (!args) {
                            vj_heap_free(explicit_args);
                            return nullptr;
                        }
                        args[0] = receiver;
                        for (size_t i = 0; i < explicit_arg_count; i++) {
                            args[1 + i] = explicit_args[i];
                        }

                        IRValue* result =
                            build_call(builder, func_ref, args, total_args, discard_result);
                        vj_heap_free(explicit_args);
                        vj_heap_free(args);
                        return ir_builder_refine_expr_result_type(builder, expr, symbols, result);
                    }
                }
            }
        }

        // If we couldn't resolve as a method, try translating as struct.method()
        // using the struct constructor pattern (e.g., ApiV1{}.get_user(id))
        if (member->object && member->object->type == EXPR_STRUCT) {
            // Handle struct literal method calls like ApiV1{}.get_user(id)
            ASTStructLit const* struct_lit = &member->object->as.struct_lit;
            if (struct_lit->type_name && struct_lit->type_name_length > 0) {
                char struct_name[256];
                size_t const sn_len = struct_lit->type_name_length < sizeof(struct_name) - 1
                                          ? struct_lit->type_name_length
                                          : sizeof(struct_name) - 1;
                memcpy(struct_name, struct_lit->type_name, sn_len);
                struct_name[sn_len] = '\0';

                char qualified_name[512];
                snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", struct_name,
                         (int)member->member_length, member->member);

                const Symbol* method_sym = symbol_table_lookup(symbols, qualified_name);
                if (method_sym && method_sym->kind == SYMBOL_FUNCTION) {
                    char linked_name[1024];
                    const char* callable_name = ir_builder_format_function_link_name(
                        builder, builder->current_source_module_path, qualified_name,
                        linked_name, sizeof(linked_name));
                    if (!callable_name) return nullptr;
                    IRFunction const* method_func = nullptr;
                    for (IRFunction const* fn = builder->module->first_function; fn;
                         fn = fn->next) {
                        if (fn->name && strcmp(fn->name, callable_name) == 0) {
                            method_func = fn;
                            break;
                        }
                    }

                    IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                    func_ref->kind = IR_VALUE_FUNCTION;
                    if (method_func) {
                        func_ref->type = method_func->type;
                    } else {
                        IRType* ret_type = ir_type_create_primitive(IR_TYPE_I64);
                        if (method_sym->type && type_is_function(method_sym->type)) {
                            Type* ret = type_function_return(method_sym->type);
                            if (ret) {
                                ret_type = ir_builder_ast_type_to_ir(builder, ret);
                            }
                        }
                        func_ref->type = ir_type_create_function(ret_type, nullptr, 0);
                    }
                    func_ref->name = vj_heap_strdup(callable_name);

                    // Translate struct literal as receiver (implicit `this`)
                    IRValue* receiver = ir_builder_translate_expr(builder, member->object, symbols);
                    if (!receiver) {
                        return nullptr;
                    }

                    // Build args: [this, explicit args plus materialized defaults].
                    ASTFuncDecl const* method_decl =
                        ir_builder_resolve_call_function_decl(builder, symbols, method_sym);
                    ASTParam* method_params = method_decl ? method_decl->params : nullptr;
                    size_t method_param_count = method_decl ? method_decl->param_count : 0;
                    if (method_decl && method_param_count > 0 && method_params &&
                        method_params[0].name && method_params[0].name_length == 4 &&
                        memcmp(method_params[0].name, "self", 4) == 0) {
                        method_params++;
                        method_param_count--;
                    }
                    IRValue** explicit_args = nullptr;
                    size_t explicit_arg_count = 0;
                    if (!ir_builder_translate_call_arguments(
                                builder, call, symbols, method_params, method_param_count,
                                method_decl ? method_decl->is_variadic : false, nullptr,
                                &explicit_args,
                                &explicit_arg_count)) {
                        return nullptr;
                    }
                    size_t const total_args = 1 + explicit_arg_count;
                    IRValue** args =
                        static_cast<IRValue**>(vj_heap_alloc(total_args * sizeof(IRValue*)));
                    if (!args) {
                        vj_heap_free(explicit_args);
                        return nullptr;
                    }
                    args[0] = receiver;
                    for (size_t i = 0; i < explicit_arg_count; i++) {
                        args[1 + i] = explicit_args[i];
                    }

                    IRValue* result =
                        build_call(builder, func_ref, args, total_args, discard_result);
                    vj_heap_free(explicit_args);
                    vj_heap_free(args);
                    return ir_builder_refine_expr_result_type(builder, expr, symbols, result);
                }
            }
        }
    }

    // Get function value (for regular function calls)
    IRValue* func_val = ir_builder_translate_expr(builder, call->callee, symbols);
    if (!func_val) {
        if (!builder->has_error && call->callee->type == EXPR_IDENTIFIER) {
            char callee_name[256];
            size_t callee_len = call->callee->as.identifier.length;
            if (callee_len >= sizeof(callee_name)) {
                callee_len = sizeof(callee_name) - 1;
            }
            memcpy(callee_name, call->callee->as.identifier.name, callee_len);
            callee_name[callee_len] = '\0';
            ir_builder_set_error(builder, "Failed to resolve callee: %s", callee_name);
        }
        return nullptr;
    }

    // If callee is a scope access or returned a string constant (function name),
    // we need to look up the function to get its type for the call
    if (call->callee->type == EXPR_SCOPE_ACCESS) {
        // For scope access, the function returns a string or lookup value
        // We need to set up a proper function type for build_call
        // Create a default function type returning float (for math functions)
        if (!vj::IRValueView{func_val}.type().is_function()) {
            IRType* return_type = ir_type_create_primitive(IR_TYPE_F64);
            IRType** param_types = nullptr;
            if (call->arg_count > 0) {
                param_types = static_cast<IRType**>(vj_heap_alloc(call->arg_count * sizeof(IRType*)));
                for (size_t i = 0; i < call->arg_count; i++) {
                    param_types[i] = ir_type_create_primitive(IR_TYPE_F64);
                }
            }
            func_val->type =
                ir_type_create_function_ex(return_type, param_types, call->arg_count, false);
            vj_heap_free(param_types);
        }
    }

    // For lambda variable invocation and direct lambda calls:
    // If func_val is a closure (IR_TYPE_PTR) or non-function type,
    // try to recover the function type from the callee's semantic type info
    auto func_val_type_view = vj::IRValueView{func_val}.type();
    if (func_val_type_view && !func_val_type_view.is_function()) {
        // Try to get function type from:
        // 1. Lambda callee's inferred type
        // 2. Identifier callee's symbol type
        ASTExpr const* callee_expr = call->callee;
        // Unwrap grouping
        if (callee_expr->type == EXPR_GROUPING) {
            callee_expr = callee_expr->as.grouping.expr;
        }

        if (callee_expr->type == EXPR_LAMBDA) {
            ASTLambdaExpr const* lambda = &callee_expr->as.lambda;
            if (lambda->inferred_type && type_is_function(lambda->inferred_type)) {
                func_val->type = ir_builder_ast_type_to_ir(builder, lambda->inferred_type);
            }
        } else if (callee_expr->type == EXPR_IDENTIFIER) {
            char name_buf[256];
            size_t const len = callee_expr->as.identifier.length < sizeof(name_buf) - 1
                                   ? callee_expr->as.identifier.length
                                   : sizeof(name_buf) - 1;
            memcpy(name_buf, callee_expr->as.identifier.name, len);
            name_buf[len] = '\0';
            const Symbol* sym = symbol_table_lookup(symbols, name_buf);
            Type* best_func_type = sym ? sym->type : nullptr;
            Type* imported_func_type = sym ? ir_builder_try_get_imported_symbol_type(builder, sym)
                                           : nullptr;
            if (imported_func_type && type_is_function(imported_func_type)) {
                best_func_type = imported_func_type;
            }
            if (best_func_type && type_is_function(best_func_type)) {
                func_val->type = ir_builder_ast_type_to_ir(builder, best_func_type);
            } else {
                ASTVarDecl const* var_decl = ir_builder_get_symbol_variable_decl(sym);
                if (var_decl && var_decl->initializer && var_decl->initializer->type == EXPR_LAMBDA) {
                    IRType* lambda_type =
                        ir_builder_get_expr_type(builder, var_decl->initializer, symbols);
                    if (lambda_type && vj::IRTypeView{lambda_type}.is_function()) {
                        func_val->type = lambda_type;
                    }
                }
            }
        }
    }

    func_val_type_view = vj::IRValueView{func_val}.type();
    bool dynamic_callable =
        func_val_type_view && func_val_type_view.kind() == vj::IRTypeKindEnum::Any;
    if (dynamic_callable) {
        IRType** dynamic_params = nullptr;
        if (call->arg_count > 0) {
            dynamic_params = static_cast<IRType**>(
                vj_heap_alloc(call->arg_count * sizeof(IRType*)));
            if (!dynamic_params) {
                ir_builder_set_error(builder, "Failed to allocate dynamic call signature");
                return nullptr;
            }
            for (size_t i = 0; i < call->arg_count; i++) {
                dynamic_params[i] = ir_type_create_primitive(IR_TYPE_ANY);
            }
        }
        func_val->type = ir_type_create_function_ex(
            ir_type_create_primitive(IR_TYPE_ANY), dynamic_params, call->arg_count, false);
        vj_heap_free(dynamic_params);
    }

    ASTFuncDecl const* direct_function_decl = nullptr;
    ASTParam* direct_params = nullptr;
    size_t direct_param_count = 0;
    bool direct_is_variadic = false;
    if (call->callee->type == EXPR_IDENTIFIER) {
        char direct_name[256];
        size_t const direct_len = call->callee->as.identifier.length < sizeof(direct_name) - 1
                                      ? call->callee->as.identifier.length
                                      : sizeof(direct_name) - 1;
        memcpy(direct_name, call->callee->as.identifier.name, direct_len);
        direct_name[direct_len] = '\0';
        const Symbol* direct_symbol = symbol_table_lookup(symbols, direct_name);
        if (!direct_symbol) {
            Scope const* global_scope = symbol_table_global_scope(symbols);
            if (global_scope) direct_symbol = symbol_table_lookup_in_scope(global_scope, direct_name);
        }
        if (direct_symbol && direct_symbol->kind == SYMBOL_FUNCTION &&
            direct_symbol->overload_next) {
            direct_symbol = call->checked_target;
            if (!direct_symbol) {
                ir_builder_set_error(builder, "Overloaded call has no checked semantic target: %s", direct_name);
                return nullptr;
            }
            if (direct_symbol) {
                IRValue* selected_function = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, direct_symbol, nullptr, direct_name);
                if (selected_function) {
                    func_val = selected_function;
                }
            }
        }
        // Deferred semantic body analysis may leave a known function-valued
        // identifier with an `any` expression type. Recover the compiler-owned
        // function ref after symbol resolution so a direct call is not
        // needlessly lowered through `_call_value`; this also preserves the
        // canonical call edge used by lazy startup closure construction.
        if (direct_symbol && direct_symbol->kind == SYMBOL_FUNCTION) {
            IRValue* direct_function = ir_builder_make_function_ref_from_symbol(
                builder, symbols, direct_symbol, nullptr, direct_name);
            if (direct_function && vj::IRValueView{direct_function}.type().is_function()) {
                func_val = direct_function;
                dynamic_callable = false;
            }
        }
        direct_function_decl =
            ir_builder_resolve_call_function_decl(builder, symbols, direct_symbol);
        if (direct_function_decl) {
            direct_params = direct_function_decl->params;
            direct_param_count = direct_function_decl->param_count;
            direct_is_variadic = direct_function_decl->is_variadic;
        } else {
            ASTVarDecl const* variable = ir_builder_get_symbol_variable_decl(direct_symbol);
            ASTExpr const* initializer = variable ? variable->initializer : nullptr;
            if (initializer && initializer->type == EXPR_LAMBDA) {
                direct_params = initializer->as.lambda.params;
                direct_param_count = initializer->as.lambda.param_count;
                direct_is_variadic =
                    direct_param_count > 0 &&
                    direct_params[direct_param_count - 1].is_variadic;
            }
        }
    } else if (call->callee->type == EXPR_LAMBDA) {
        direct_params = call->callee->as.lambda.params;
        direct_param_count = call->callee->as.lambda.param_count;
        direct_is_variadic = direct_param_count > 0 &&
                             direct_params[direct_param_count - 1].is_variadic;
    }

    // Translate explicit arguments and materialize any trailing defaults.
    IRValue** args = nullptr;
    size_t arg_count = 0;
    if (!ir_builder_translate_call_arguments(builder, call, symbols, direct_params,
                                             direct_param_count, direct_is_variadic,
                                             direct_function_decl,
                                             &args, &arg_count)) return nullptr;

    IRValue* call_func = func_val;
    IRValue** call_args = args;
    size_t call_arg_count = arg_count;
    IRValue** dynamic_args = nullptr;
    if (dynamic_callable) {
        IRType** dispatch_params = static_cast<IRType**>(
            vj_heap_alloc((arg_count + 1) * sizeof(IRType*)));
        if (!dispatch_params) {
            vj_heap_free(args);
            ir_builder_set_error(builder, "Failed to allocate dynamic call contract");
            return nullptr;
        }
        for (size_t i = 0; i < arg_count + 1; i++) {
            dispatch_params[i] = ir_type_create_primitive(IR_TYPE_ANY);
        }
        IRType* dispatch_type = ir_type_create_function_ex(
            ir_type_create_primitive(IR_TYPE_ANY), dispatch_params, arg_count + 1, false);
        vj_heap_free(dispatch_params);
        call_func = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        dynamic_args = static_cast<IRValue**>(
            vj_heap_alloc((arg_count + 1) * sizeof(IRValue*)));
        if (!call_func || !dynamic_args) {
            vj_heap_free(call_func);
            vj_heap_free(dynamic_args);
            vj_heap_free(args);
            ir_builder_set_error(builder, "Failed to allocate dynamic call dispatch");
            return nullptr;
        }
        call_func->kind = IR_VALUE_FUNCTION;
        call_func->name = vj_heap_strdup("_call_value");
        call_func->type = dispatch_type;
        dynamic_args[0] = func_val;
        for (size_t i = 0; i < arg_count; i++) {
            dynamic_args[i + 1] = args[i];
        }
        call_args = dynamic_args;
        call_arg_count = arg_count + 1;
    }
    IRValue* result = build_call(builder, call_func, call_args, call_arg_count, discard_result);
    if (dynamic_callable) {
        // The IR instruction owns the synthetic function reference until code generation.
        vj_heap_free(dynamic_args);
    }
    vj_heap_free(args);
    if (!result && !discard_result && !builder->has_error) {
        Type* semantic_call_type = ir_builder_get_semantic_expr_type(builder, expr, symbols);
        Type const* resolved_call_type = semantic_call_type
                                             ? type_resolve(semantic_call_type)
                                             : nullptr;
        if (resolved_call_type &&
            vj::TypeView(resolved_call_type).kind() == vj::TypeKindEnum::Never) {
            // `never` is a non-returning value-level call. Its runtime ABI is
            // void, so build_call intentionally has no result; that is valid
            // here and must not be reported as a failed value production.
            return nullptr;
        }
        const char* callee_name = func_val && func_val->name ? func_val->name : "<unknown>";
        auto const function_type_view = vj::IRTypeView{func_val ? func_val->type : nullptr};
        auto const return_type_view = function_type_view.function_return_type();
        const char* type_name =
            (function_type_view.is_function() && return_type_view)
                ? ir_builder_ir_type_kind_name(
                      static_cast<IRTypeKind>(return_type_view.kind()))
                : "<unknown>";
        ir_builder_set_error(builder, "Call did not produce a value: %s returns %s",
                             callee_name, type_name);
    }
    return ir_builder_refine_expr_result_type(builder, expr, symbols, result);
}

static bool array_literal_has_spread(const ASTArrayLit* array_lit) {
    if (!array_lit || !array_lit->is_spread) {
        return false;
    }
    for (size_t i = 0; i < array_lit->count; i++) {
        if (array_lit->is_spread[i]) {
            return true;
        }
    }
    return false;
}

static IRValue* translate_array_literal_with_spread(IRBuilder* builder, ASTExpr* expr,
                                                     SymbolTable* symbols) {
    ASTArrayLit const* array_lit = &expr->as.array;
    const Symbol* new_sym = symbol_table_lookup(symbols, "_array_new");
    const Symbol* push_sym = symbol_table_lookup(symbols, "_array_push");
    const Symbol* concat_sym = symbol_table_lookup(symbols, "_array_concat");
    if (!new_sym || !push_sym || !concat_sym || new_sym->kind != SYMBOL_FUNCTION ||
        push_sym->kind != SYMBOL_FUNCTION || concat_sym->kind != SYMBOL_FUNCTION) {
        ir_builder_set_error(builder, "Array spread runtime contract is unavailable");
        return nullptr;
    }

    IRValue* new_fn = ir_builder_make_function_ref_from_symbol(
        builder, symbols, new_sym, nullptr, "_array_new");
    IRValue* push_fn = ir_builder_make_function_ref_from_symbol(
        builder, symbols, push_sym, nullptr, "_array_push");
    IRValue* concat_fn = ir_builder_make_function_ref_from_symbol(
        builder, symbols, concat_sym, nullptr, "_array_concat");
    if (!new_fn || !push_fn || !concat_fn) {
        ir_builder_set_error(builder, "Unable to resolve array spread runtime");
        return nullptr;
    }

    IRValue* result = build_call(builder, new_fn, nullptr, 0, false);
    if (!result) {
        return nullptr;
    }

    for (size_t i = 0; i < array_lit->count; i++) {
        IRValue* element = ir_builder_translate_expr(builder, array_lit->elements[i], symbols);
        if (!element) {
            return nullptr;
        }
        if (array_lit->is_spread && array_lit->is_spread[i]) {
            IRValue* args[2] = {result, element};
            result = build_call(builder, concat_fn, args, 2, false);
        } else {
            IRValue* args[2] = {result, element};
            result = build_call(builder, push_fn, args, 2, false);
        }
        if (!result) {
            return nullptr;
        }
    }
    return result;
}

static IRValue* translate_array_literal(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTArrayLit const* array_lit = &expr->as.array;
    if (array_lit->count > static_cast<size_t>(INT64_MAX)) {
        ir_builder_set_error(builder, "Array literal is too large for the IR index type");
        return nullptr;
    }
    if (array_literal_has_spread(array_lit)) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
        ir_builder_set_error(builder, "C++ array spread construction is not implemented");
        return nullptr;
#else
        return translate_array_literal_with_spread(builder, expr, symbols);
#endif
    }

    Type const* semantic_array_type =
        type_resolve(ir_builder_get_semantic_expr_type(builder, expr, symbols));
    const TypeArray* semantic_array_info =
        semantic_array_type ? vj::TypeView(semantic_array_type).as_array() : nullptr;

#ifndef VJ_CPP_PRODUCT_EXECUTION
    const Type* semantic_element_type =
        semantic_array_info ? type_resolve(semantic_array_info->element_type) : nullptr;
    bool const semantic_any_array =
        semantic_array_info && semantic_element_type &&
        vj::TypeView(semantic_element_type).kind() == vj::TypeKindEnum::Any;

#endif
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (!semantic_array_info || array_lit->count > SIZE_MAX / sizeof(IRValue*)) {
        ir_builder_set_error(builder, "C++ array literal requires a checked array type and bounded operands");
        return nullptr;
    }
    auto* array_type = ir_builder_ast_type_to_ir(builder, const_cast<Type*>(semantic_array_type));
    if (!array_type || array_type->kind != IR_TYPE_ARRAY) {
        ir_builder_set_error(builder, "Cannot preserve checked array literal type");
        return nullptr;
    }
    std::vector<IRValue*> elements;
    elements.reserve(array_lit->count);
    for (size_t index = 0; index < array_lit->count; ++index) {
        auto* element = ir_builder_translate_expr(builder, array_lit->elements[index], symbols);
        if (!element) return nullptr;
        ir_module_register_owned_value(builder->module, element);
        elements.push_back(element);
    }
    auto* construction = ir_inst_create(IR_ARRAY_INIT, array_type);
    if (!construction) {
        ir_builder_set_error(builder, "Cannot allocate complete array construction");
        return nullptr;
    }
    ir_block_append_inst(builder->current_block, construction);
    if (elements.size() <= sizeof(construction->operands_inline) / sizeof(construction->operands_inline[0])) {
        for (auto* element : elements) ir_inst_add_operand(construction, element);
    } else {
        construction->operands = static_cast<IRValue**>(vj_heap_alloc(elements.size() * sizeof(IRValue*)));
        if (!construction->operands) {
            ir_builder_set_error(builder, "Cannot allocate complete array operand table");
            return nullptr;
        }
        construction->operand_count = elements.size();
        construction->operand_capacity = elements.size();
        std::copy(elements.begin(), elements.end(), construction->operands);
    }
    auto* array = ir_builder_create_temp(builder, array_type);
    if (!array) {
        ir_builder_set_error(builder, "Cannot allocate complete array result");
        return nullptr;
    }
    construction->result = array;
    array->reg.def = construction;
    return array;
#else
    if (array_lit->count == 0) {
        // Empty array - create array with size 0
        IRType* elem_type = ir_type_create_primitive(IR_TYPE_I64);
        IRType* array_type = ir_type_create_array(elem_type, 0);
        IRValue* size_val = ir_value_create_const_int(0, IR_TYPE_I64);
        ir_module_register_owned_value(builder->module, size_val);

        IRInstruction* inst = ir_inst_create(IR_ARRAY_NEW, array_type);
        IRValue* result = ir_builder_create_temp(builder, array_type);
        inst->result = result;
        result->reg.def = inst;
        ir_inst_add_operand(inst, size_val);
        ir_block_append_inst(builder->current_block, inst);
        return result;
    }

    // Translate all element expressions
    IRValue** element_values = static_cast<IRValue**>(vj_heap_alloc(sizeof(IRValue*) * array_lit->count));
    if (!element_values) {
        ir_builder_set_error(builder, "Failed to allocate memory for array elements");
        return nullptr;
    }

    IRType* elem_type = nullptr;
    bool heterogeneous = false;
    for (size_t i = 0; i < array_lit->count; i++) {
        element_values[i] = ir_builder_translate_expr(builder, array_lit->elements[i], symbols);
        if (!element_values[i]) {
            vj_heap_free(element_values);
            return nullptr;
        }
        ir_module_register_owned_value(builder->module, element_values[i]);

        // Arrays store boxed values at runtime. Preserve a concrete element
        // type only while every element has the same IR representation;
        // otherwise reads must remain dynamic so native code can unpack each
        // value using its own tag.
        if (i == 0 && element_values[i]->type) {
            elem_type = element_values[i]->type;
        } else if (elem_type && element_values[i]->type &&
                   vj::IRTypeView{elem_type}.kind() !=
                       vj::IRValueView{element_values[i]}.type().kind()) {
            heterogeneous = true;
        }
    }

    if (semantic_any_array || heterogeneous) {
        elem_type = ir_type_create_primitive(IR_TYPE_ANY);
    } else if (!elem_type) {
        elem_type = ir_type_create_primitive(IR_TYPE_I64);
    }

    // Create array type
    IRType* array_type = ir_type_create_array(elem_type, array_lit->count);

    // Allocate array
    IRValue* size_val =
        ir_value_create_const_int(static_cast<int64_t>(array_lit->count), IR_TYPE_I64);
    ir_module_register_owned_value(builder->module, size_val);
    IRInstruction* new_inst = ir_inst_create(IR_ARRAY_NEW, array_type);
    IRValue* array = ir_builder_create_temp(builder, array_type);
    new_inst->result = array;
    array->reg.def = new_inst;
    ir_inst_add_operand(new_inst, size_val);
    ir_block_append_inst(builder->current_block, new_inst);

    // Store each element
    for (size_t i = 0; i < array_lit->count; i++) {
        IRValue* idx = ir_value_create_const_int(static_cast<int64_t>(i), IR_TYPE_I64);
        ir_module_register_owned_value(builder->module, idx);
        IRInstruction* set_inst =
            ir_inst_create(IR_ARRAY_SET, ir_type_create_primitive(IR_TYPE_VOID));
        ir_inst_add_operand(set_inst, array);
        ir_inst_add_operand(set_inst, idx);
        ir_inst_add_operand(set_inst, element_values[i]);
        ir_block_append_inst(builder->current_block, set_inst);
    }

    vj_heap_free(element_values);
    return array;
#endif
}

static IRValue* translate_object_literal(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    if (!builder || !expr || expr->type != EXPR_OBJECT || !symbols) {
        return nullptr;
    }

    const Symbol* new_sym = symbol_table_lookup(symbols, "_json_static_object_new");
    const Symbol* set_sym = symbol_table_lookup(symbols, "_json_static_object_set");
    if (!new_sym || !set_sym || new_sym->kind != SYMBOL_FUNCTION ||
        set_sym->kind != SYMBOL_FUNCTION) {
        ir_builder_set_error(builder, "JSON object runtime contract is unavailable");
        return nullptr;
    }

    IRValue* new_fn = ir_builder_make_function_ref_from_symbol(
        builder, symbols, new_sym, nullptr, "_json_static_object_new");
    if (!new_fn) {
        ir_builder_set_error(builder, "Unable to resolve JSON object constructor");
        return nullptr;
    }

    IRValue* object = build_call(builder, new_fn, nullptr, 0, false);
    if (!object) {
        ir_builder_set_error(builder, "Unable to create JSON object literal");
        return nullptr;
    }

    IRValue* set_fn = ir_builder_make_function_ref_from_symbol(
        builder, symbols, set_sym, nullptr, "_json_static_object_set");
    if (!set_fn) {
        ir_builder_set_error(builder, "Unable to resolve JSON object field setter");
        return nullptr;
    }

    const Symbol* set_string_sym = nullptr;
    IRValue* set_string_fn = nullptr;
    const Symbol* set_array_sym = nullptr;
    IRValue* set_array_fn = nullptr;

    const Symbol* merge_sym = symbol_table_lookup(symbols, "_json_merge_value");
    IRValue* merge_fn = nullptr;
    for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
        const ASTStructField* field = &expr->as.object_lit.fields[i];
        IRValue* value = ir_builder_translate_expr(builder, field->value, symbols);
        if (!value) {
            return nullptr;
        }

        if (field->is_spread) {
            if (!merge_fn) {
                if (!merge_sym || merge_sym->kind != SYMBOL_FUNCTION) {
                    ir_builder_set_error(builder, "JSON object merge runtime contract is unavailable");
                    return nullptr;
                }
                merge_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, merge_sym, nullptr, "_json_merge_value");
                if (!merge_fn) {
                    ir_builder_set_error(builder, "Unable to resolve JSON object merge runtime");
                    return nullptr;
                }
            }
            IRValue* args[2] = {object, value};
            object = build_call(builder, merge_fn, args, 2, false);
            if (!object) {
                return nullptr;
            }
            continue;
        }

        IRValue* key = ir_builder_get_or_create_string(builder, field->name,
                                                        field->name_length);
        IRValue* args[3] = {object, key, value};
        IRValue* field_setter = set_fn;
        Type* semantic_value_type = type_resolve(
            ir_builder_get_semantic_expr_type(builder, field->value, symbols));
        bool const is_array_value =
            (semantic_value_type &&
             vj::TypeView(semantic_value_type).kind() == vj::TypeKindEnum::Array) ||
            (value->type && vj::IRTypeView{value->type}.kind() == vj::IRTypeKindEnum::Array);
        if (is_array_value) {
            if (!set_array_sym) {
                set_array_sym = symbol_table_lookup(symbols, "_json_static_object_set_array");
                if (!set_array_sym || set_array_sym->kind != SYMBOL_FUNCTION) {
                    ir_builder_set_error(builder,
                                         "JSON array object field setter contract is unavailable");
                    return nullptr;
                }
                set_array_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, set_array_sym, nullptr, "_json_static_object_set_array");
                if (!set_array_fn) {
                    ir_builder_set_error(builder,
                                         "Unable to resolve JSON array object field setter");
                    return nullptr;
                }
            }
            field_setter = set_array_fn;
        } else if ((semantic_value_type &&
             vj::TypeView(semantic_value_type).kind() == vj::TypeKindEnum::String) ||
            (value->type && vj::IRTypeView{value->type}.kind() == vj::IRTypeKindEnum::String)) {
            if (!set_string_sym) {
                set_string_sym = symbol_table_lookup(symbols, "_json_static_object_set_string");
                if (!set_string_sym || set_string_sym->kind != SYMBOL_FUNCTION) {
                    ir_builder_set_error(builder,
                                         "JSON string object field setter contract is unavailable");
                    return nullptr;
                }
                set_string_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, set_string_sym, nullptr, "_json_static_object_set_string");
                if (!set_string_fn) {
                    ir_builder_set_error(builder,
                                         "Unable to resolve JSON string object field setter");
                    return nullptr;
                }
            }
            field_setter = set_string_fn;
        }
        // Keep the setter result in the IR even though the object literal does
        // not expose it. Native lowering needs the call's concrete return
        // value to preserve the mutating JSON operation across the AOT ABI;
        // dropping it here made the VM and LLVM paths diverge.
        if (!build_call(builder, field_setter, args, 3, false)) {
            ir_builder_set_error(builder, "Unable to set JSON object literal field");
            return nullptr;
        }
    }

    return object;
}

static IRType* ir_builder_specialize_struct_literal_type(IRBuilder* builder,
                                                          ASTStructLit* struct_lit,
                                                          SymbolTable* symbols,
                                                          Type* semantic_type,
                                                          IRType* ir_type) {
    if (!builder || !struct_lit || !symbols || !semantic_type || !ir_type ||
        !vj::IRTypeView{ir_type}.is_struct() ||
        vj::TypeView(semantic_type).kind() != vj::TypeKindEnum::Struct) {
        return ir_type;
    }

    const auto semantic_view = vj::TypeView(semantic_type);
    const auto type_parameters = semantic_view.struct_type_parameters();
    const auto fields = semantic_view.struct_fields();
    const auto applied_arguments = semantic_view.struct_applied_arguments();
    if (type_parameters.empty() || fields.empty()) {
        return ir_type;
    }

    char identity[512] = {0};
    auto const ir_type_view = vj::IRTypeView{ir_type};
    const char* base_name = ir_type_view.name().empty()
                                ? semantic_view.name().data()
                                : ir_type_view.name().data();
    if (!base_name || base_name[0] == '\0') {
        return ir_type;
    }
    const char* generic_open = strchr(base_name, '<');
    size_t const base_length =
        generic_open ? (size_t)(generic_open - base_name) : strlen(base_name);
    int const written = snprintf(identity, sizeof(identity), "%.*s<", (int)base_length, base_name);
    if (written <= 0 || (size_t)written >= sizeof(identity)) {
        return ir_type;
    }
    size_t offset = (size_t)written;

    for (size_t param_index = 0; param_index < type_parameters.size(); ++param_index) {
        const TypeParam& param = type_parameters[param_index];
        Type* argument_semantic_type = nullptr;
        if (param_index < applied_arguments.size() && applied_arguments[param_index]) {
            argument_semantic_type = const_cast<Type*>(applied_arguments[param_index]);
        }
        for (const TypeField& field : fields) {
            if (argument_semantic_type) {
                break;
            }
            Type const* field_type = type_resolve(field.type);
            const char* field_var_name = field_type ? vj::TypeView(field_type).var_name() : nullptr;
            if (!field_var_name || strlen(field_var_name) != param.name_length ||
                strncmp(field_var_name, param.name, param.name_length) != 0) {
                continue;
            }
            for (size_t literal_index = 0; literal_index < struct_lit->field_count;
                 ++literal_index) {
                ASTStructField const* literal_field = &struct_lit->fields[literal_index];
                if (literal_field->name_length == field.name_length &&
                    strncmp(literal_field->name, field.name, field.name_length) == 0) {
                    argument_semantic_type = ir_builder_get_semantic_expr_type(
                        builder, literal_field->value, symbols);
                    break;
                }
            }
            break;
        }
        if (!argument_semantic_type) {
            return ir_type;
        }
        size_t const previous_offset = offset;
        offset = ir_builder_append_type_identity(argument_semantic_type, identity,
                                                 sizeof(identity), offset);
        if (offset == previous_offset) {
            return ir_type;
        }
        if (param_index + 1 < type_parameters.size()) {
            if (offset + 1 >= sizeof(identity)) {
                return ir_type;
            }
            identity[offset++] = ',';
            identity[offset] = '\0';
        }
    }
    if (offset + 1 >= sizeof(identity)) {
        return ir_type;
    }
    identity[offset++] = '>';
    identity[offset] = '\0';

    IRType* specialized = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
    if (!specialized) {
        return ir_type;
    }
    *specialized = *ir_type;
    specialized->name = vj_heap_strdup(identity);
    specialized->name_length = strlen(identity);
    return specialized;
}

static IRValue* translate_struct_literal(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTStructLit* struct_lit = &expr->as.struct_lit;

    if (!struct_lit->type_name || struct_lit->type_name_length == 0) {
        ir_builder_set_error(builder, "Struct literal missing type name");
        return nullptr;
    }

    // Create null-terminated type name for symbol lookup
    char type_name_buf[256];
    size_t const len = struct_lit->type_name_length < sizeof(type_name_buf) - 1
                           ? struct_lit->type_name_length
                           : sizeof(type_name_buf) - 1;
    memcpy(type_name_buf, struct_lit->type_name, len);
    type_name_buf[len] = '\0';

    const Symbol* struct_sym = symbol_table_lookup(symbols, type_name_buf);
    Type* struct_type_semantic = nullptr;
    if (expr->inferred_type) {
        Type const* inferred = type_resolve(expr->inferred_type);
        if (inferred && vj::TypeView(inferred).kind() == vj::TypeKindEnum::Struct) {
            struct_type_semantic = expr->inferred_type;
        }
    }
    if (!struct_type_semantic) {
        struct_type_semantic =
            ir_builder_resolve_semantic_type_name(builder, symbols, type_name_buf, len);
    }
    if (!struct_type_semantic && builder->current_inline_module_prefix[0] != '\0') {
        char qualified_type_name[512];
        int const written = snprintf(qualified_type_name, sizeof(qualified_type_name), "%s::%s",
                                     builder->current_inline_module_prefix, type_name_buf);
        if (written > 0 && (size_t)written < sizeof(qualified_type_name)) {
            struct_type_semantic = ir_builder_resolve_semantic_type_name(
                builder, symbols, qualified_type_name, (size_t)written);
        }
    }
    if (!struct_type_semantic) {
        struct_type_semantic = ir_builder_resolve_unique_qualified_type_suffix(
            builder, symbols, type_name_buf, len);
    }

    if (!struct_type_semantic) {
        ir_builder_set_error(builder, "Undefined struct type: %s", type_name_buf);
        return nullptr;
    }

    // Get the struct type from the symbol
    Type* resolved_struct_type = type_resolve(struct_type_semantic);
    if (!struct_type_semantic || !resolved_struct_type ||
        vj::TypeView(resolved_struct_type).kind() != vj::TypeKindEnum::Struct) {
        ir_builder_set_error(builder, "Symbol is not a struct type: %s", type_name_buf);
        return nullptr;
    }
    const auto resolved_struct_fields = vj::TypeView(resolved_struct_type).struct_fields();
    // Create IR struct type from declared semantic struct type to preserve canonical layout.
    IRType* ir_struct_type = ir_builder_ast_type_to_ir(builder, resolved_struct_type);
    if (!vj::IRTypeView{ir_struct_type}.is_struct()) {
        ir_builder_set_error(builder, "Failed to create IR struct type for: %s", type_name_buf);
        return nullptr;
    }
    ir_struct_type = ir_builder_specialize_struct_literal_type(
        builder, struct_lit, symbols, resolved_struct_type, ir_struct_type);

    // A generic struct literal in a return position may contain only values
    // such as null, which cannot infer the type parameter from the field
    // expression. Preserve the already-resolved applied return identity when
    // it names the same struct instead of falling back to the unspecialized
    // owner layout.
    IRType* return_type = nullptr;
    if (builder->current_function && builder->current_function->type) {
        return_type = ir_function_completion_type(builder->current_function);
    }
    auto const return_type_view = vj::IRTypeView{return_type};
    auto struct_type_view = vj::IRTypeView{ir_struct_type};
    if (return_type_view.is_struct() && !return_type_view.name().empty() &&
        struct_type_view.is_struct() && !struct_type_view.name().empty()) {
        const char* return_name = return_type_view.name().data();
        const char* literal_name = struct_type_view.name().data();
        const char* return_open = strchr(return_name, '<');
        const char* literal_open = strchr(literal_name, '<');
        size_t const return_base_length =
            return_open ? (size_t)(return_open - return_name) : return_type_view.name().size();
        size_t const literal_base_length = literal_open
                                               ? (size_t)(literal_open - literal_name)
                                               : struct_type_view.name().size();
        if (return_open && return_base_length == literal_base_length &&
            strncmp(return_name, literal_name, return_base_length) == 0) {
            ir_struct_type = return_type;
        }
    }
    struct_type_view = vj::IRTypeView{ir_struct_type};

#ifdef VJ_CPP_PRODUCT_EXECUTION
    // Evaluate source fields before publishing a complete record. The operand
    // table uses declared order; expression evaluation retains source order.
    std::vector<IRValue*> initialized_fields(struct_type_view.struct_fields().size(), nullptr);
    IRValue* struct_val = nullptr;
#else
    // Create new struct instance
    IRInstruction* new_inst = ir_inst_create(IR_STRUCT_NEW, ir_struct_type);
    IRValue* struct_val = ir_builder_create_temp(builder, ir_struct_type);
    new_inst->result = struct_val;
    struct_val->reg.def = new_inst;
    ir_block_append_inst(builder->current_block, new_inst);
#endif

    // Translate and set each field value using declared field indices.
    for (size_t i = 0; i < struct_lit->field_count; i++) {
        ASTStructField const* field = &struct_lit->fields[i];

        size_t field_index = SIZE_MAX;
        auto const struct_field_names = struct_type_view.struct_field_names();
        if (!struct_field_names.empty()) {
            for (size_t j = 0; j < struct_field_names.size(); j++) {
                const char* decl_name = struct_field_names[j];
                if (!decl_name) {
                    continue;
                }

                if (strlen(decl_name) == field->name_length &&
                    strncmp(decl_name, field->name, field->name_length) == 0) {
                    field_index = j;
                    break;
                }
            }
        }

        // Fallback: use semantic struct field metadata when IR field names are
        // unavailable (can happen for some imported-module type paths).
        if (field_index == SIZE_MAX) {
            for (size_t j = 0; j < resolved_struct_fields.size(); j++) {
                const TypeField& sem_field = resolved_struct_fields[j];
                if (!sem_field.name) {
                    continue;
                }
                if (sem_field.name_length == field->name_length &&
                    strncmp(sem_field.name, field->name, field->name_length) == 0) {
                    field_index = j;
                    break;
                }
            }
        }

        // Final fallback: resolve from AST struct declaration attached to symbol.
        if (field_index == SIZE_MAX) {
            ASTStructDecl const* struct_decl = ir_builder_get_symbol_struct_decl(struct_sym);
            if (struct_decl) {
                for (size_t j = 0; j < struct_decl->field_count; j++) {
                    ASTStructFieldDecl const* decl_field = &struct_decl->fields[j];
                    if (decl_field->name_length == field->name_length &&
                        strncmp(decl_field->name, field->name, field->name_length) == 0) {
                        field_index = j;
                        break;
                    }
                }
            }
        }

        if (field_index == SIZE_MAX) {
            ir_builder_set_error(builder, "Unknown field '%.*s' in struct literal %s",
                                 (int)field->name_length, field->name, type_name_buf);
            return nullptr;
        }
#ifdef VJ_CPP_PRODUCT_EXECUTION
        if (field_index >= initialized_fields.size() || initialized_fields[field_index]) {
            ir_builder_set_error(builder, "Invalid or duplicate declared field in record literal: %s",
                                 type_name_buf);
            return nullptr;
        }
#endif

        // Translate field value expression. Empty array literals need the
        // declared field type as context, otherwise they default to [i64].
        IRValue* field_value = nullptr;
        IRType* expected_field_type = nullptr;
        auto const struct_field_types = struct_type_view.struct_fields();
        if (field_index < struct_field_types.size()) {
            expected_field_type = struct_field_types[field_index];
        }

        Type* declared_field_type = nullptr;
        if (field_index < resolved_struct_fields.size()) {
            declared_field_type = type_resolve(resolved_struct_fields[field_index].type);
        }
        if (field->value && field->value->type == EXPR_LAMBDA && declared_field_type &&
            vj::TypeView(declared_field_type).kind() == vj::TypeKindEnum::Function) {
            // Preserve the declared field ABI when lowering imported generic struct
            // literals. Without this context a lambda returning a string can be emitted
            // with a concrete string ABI even though the field is func(...) -> any.
            field->value->inferred_type = declared_field_type;
            field->value->as.lambda.inferred_type = declared_field_type;
        }
        if (field->value && field->value->type == EXPR_ARRAY &&
            field->value->as.array.count == 0 &&
            vj::IRTypeView{expected_field_type}.is_array()) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            IRInstruction* empty_array_inst = ir_inst_create(IR_ARRAY_INIT, expected_field_type);
            if (!empty_array_inst) {
                ir_builder_set_error(builder, "Cannot allocate complete array field construction");
                return nullptr;
            }
            ir_block_append_inst(builder->current_block, empty_array_inst);
            field_value = ir_builder_create_temp(builder, expected_field_type);
            if (!field_value) {
                ir_builder_set_error(builder, "Cannot allocate complete array field result");
                return nullptr;
            }
            empty_array_inst->result = field_value;
            field_value->reg.def = empty_array_inst;
#else
            IRInstruction* empty_array_inst = ir_inst_create(IR_ARRAY_NEW, expected_field_type);
            field_value = ir_builder_create_temp(builder, expected_field_type);
            empty_array_inst->result = field_value;
            field_value->reg.def = empty_array_inst;
            ir_inst_add_operand(empty_array_inst, ir_value_create_const_int(0, IR_TYPE_I64));
            ir_block_append_inst(builder->current_block, empty_array_inst);
#endif
#ifdef VJ_CPP_PRODUCT_EXECUTION
        } else if (field->value && field->value->type == EXPR_NULL &&
                   expected_field_type && expected_field_type->kind == IR_TYPE_NULLABLE) {
            // The checked field declaration supplies the optional identity.
            // Absence is a typed value, not a legacy void-pointer constant.
            IRInstruction* absent = ir_inst_create(IR_OPTIONAL_NONE, expected_field_type);
            if (!absent) {
                ir_builder_set_error(builder, "Cannot allocate optional field absence");
                return nullptr;
            }
            // Transfer instruction ownership before any subsequent allocation.
            ir_block_append_inst(builder->current_block, absent);
            field_value = ir_builder_create_temp(builder, expected_field_type);
            if (!field_value) {
                ir_builder_set_error(builder, "Cannot allocate optional field value");
                return nullptr;
            }
            absent->result = field_value;
            field_value->reg.def = absent;
#endif
        } else {
            field_value = ir_builder_translate_expr(builder, field->value, symbols);
        }
        if (field_value != nullptr && field->value != nullptr
#ifdef VJ_CPP_PRODUCT_EXECUTION
            && !(field->value->type == EXPR_NULL && expected_field_type &&
                 expected_field_type->kind == IR_TYPE_NULLABLE)
#endif
        ) {
            field_value = ir_builder_refine_expr_result_type(
                builder, field->value, symbols, field_value);
        }
        if (!field_value) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (!builder->has_error)
                ir_builder_set_error(builder, "Failed to build record field '%.*s'",
                                     (int)field->name_length, field->name);
            return nullptr;
#else
            IRType* fallback_type = nullptr;
            if (expected_field_type) {
                fallback_type = expected_field_type;
            }
            if (!fallback_type) {
                fallback_type = ir_type_create_primitive(IR_TYPE_I64);
            }

            IRInstruction* undef_inst = ir_inst_create(IR_UNDEF, fallback_type);
            IRValue* undef_val = ir_builder_create_temp(builder, fallback_type);
            undef_inst->result = undef_val;
            undef_val->reg.def = undef_inst;
            ir_block_append_inst(builder->current_block, undef_inst);
            field_value = undef_val;

            builder->has_error = false;
            if (builder->error_message) {
                vj_heap_free(builder->error_message);
                builder->error_message = nullptr;
            }
#endif
        }

        Type* actual_field_type =
            ir_builder_get_semantic_expr_type(builder, field->value, symbols);
        const bool declared_interface =
            declared_field_type &&
            vj::TypeView(declared_field_type).kind() == vj::TypeKindEnum::Interface;
        Type* resolved_actual_field_type = actual_field_type ? type_resolve(actual_field_type) : nullptr;
        if (declared_field_type && actual_field_type &&
            declared_interface && resolved_actual_field_type &&
            vj::TypeView(resolved_actual_field_type).kind() == vj::TypeKindEnum::Struct &&
            type_struct_implements(resolved_actual_field_type, declared_field_type) &&
            // A generic interface field can retain the concrete semantic type even
            // after its expression has already been wrapped at the declaration
            // boundary. Do not wrap that interface pointer a second time: the VM
            // and native backends require IR_INTERFACE_WRAP to consume a concrete
            // struct value, not an existing interface wrapper.
            (!field_value || !vj::IRValueView{field_value}.type().is_pointer())) {
            IRValue* wrapped = ir_builder_wrap_concrete_as_interface(
                builder, symbols, declared_field_type, actual_field_type, field_value);
            if (!wrapped) return nullptr;
            field_value = wrapped;
        }

#ifdef VJ_CPP_PRODUCT_EXECUTION
        initialized_fields[field_index] = field_value;
#else
        // Create IR_STRUCT_SET instruction to set the field
        IRInstruction* set_inst =
            ir_inst_create(IR_STRUCT_SET, ir_type_create_primitive(IR_TYPE_VOID));
        ir_inst_add_operand(set_inst, struct_val);

        // Add declared field index as a constant operand
        IRValue* idx_val = ir_value_create_const_int((int64_t)field_index, IR_TYPE_I64);
        ir_inst_add_operand(set_inst, idx_val);

        // Add field value
        ir_inst_add_operand(set_inst, field_value);

        ir_block_append_inst(builder->current_block, set_inst);
#endif
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    for (auto* field : initialized_fields) {
        if (!field) {
            ir_builder_set_error(builder, "Record literal does not initialize every declared field: %s",
                                 type_name_buf);
            return nullptr;
        }
    }
    IRInstruction* new_inst = ir_inst_create(IR_RECORD_INIT, ir_struct_type);
    if (!new_inst) {
        ir_builder_set_error(builder, "Failed to allocate record construction instruction");
        return nullptr;
    }
    ir_block_append_inst(builder->current_block, new_inst);
    // Record field counts are independent of the legacy closure operand limit.
    const auto field_count = initialized_fields.size();
    if (field_count > SIZE_MAX / sizeof(IRValue*)) {
        ir_builder_set_error(builder, "Record field table exceeds the address-space limit");
        return nullptr;
    }
    new_inst->operands = new_inst->operands_inline;
    new_inst->operand_capacity = 4;
    if (field_count > 4) {
        auto** fields = static_cast<IRValue**>(vj_heap_alloc(field_count * sizeof(IRValue*)));
        if (!fields) {
            ir_builder_set_error(builder, "Failed to allocate record field table");
            return nullptr;
        }
        new_inst->operands = fields;
        new_inst->operand_capacity = field_count;
    }
    if (field_count != 0)
        memcpy(new_inst->operands, initialized_fields.data(), field_count * sizeof(IRValue*));
    new_inst->operand_count = field_count;
    struct_val = ir_builder_create_temp(builder, ir_struct_type);
    if (!struct_val) {
        ir_builder_set_error(builder, "Failed to allocate record construction result");
        return nullptr;
    }
    new_inst->result = struct_val;
    struct_val->reg.def = new_inst;
#endif

    return struct_val;
}

static IRValue* translate_index_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTIndexExpr const* index = &expr->as.index;

    if (IRValue* overloaded = translate_operator_call(
            builder, ast_token_kind(TOKEN_LBRACKET), index->array, index->index, symbols)) {
        return ir_builder_refine_expr_result_type(builder, expr, symbols, overloaded);
    }

    // Translate array expression
    IRValue* array = ir_builder_translate_expr(builder, index->array, symbols);
    if (!array) {
        return nullptr;
    }

    // Translate index expression
    IRValue* idx = ir_builder_translate_expr(builder, index->index, symbols);
    if (!idx) {
        return nullptr;
    }

    // Dynamic JSON values use the same typed-any runtime contract as object
    // literals. Select the operation from the semantic key type, not only from
    // literal syntax, so `object[key]` and `array[index]` remain dynamic-safe.
    auto const array_type_view = vj::IRValueView{array}.type();
    if (array_type_view && array_type_view.kind() == vj::IRTypeKindEnum::Any) {
        const char* builtin_name = nullptr;
        Type const* semantic_index_type =
            type_resolve(ir_builder_get_semantic_expr_type(builder, index->index, symbols));
        if ((semantic_index_type &&
             vj::TypeView(semantic_index_type).kind() == vj::TypeKindEnum::String) ||
            (index->index && index->index->type == EXPR_STRING)) {
            builtin_name = "_json_object_get_value";
        } else if ((semantic_index_type &&
                    vj::TypeView(semantic_index_type).kind() == vj::TypeKindEnum::Int) ||
                   (index->index && index->index->type == EXPR_INTEGER)) {
            builtin_name = "_json_array_get_value";
        }

        if (builtin_name) {
            const Symbol* builtin = symbol_table_lookup(symbols, builtin_name);
            if (!builtin || builtin->kind != SYMBOL_FUNCTION) {
                ir_builder_set_error(builder, "JSON dynamic index runtime contract is unavailable");
                return nullptr;
            }
            IRValue* function = ir_builder_make_function_ref_from_symbol(
                builder, symbols, builtin, nullptr, builtin_name);
            if (!function) {
                ir_builder_set_error(builder, "Unable to resolve JSON dynamic index runtime");
                return nullptr;
            }
            IRValue* args[2] = {array, idx};
            return build_call(builder, function, args, 2, false);
        }
    }

    // Get element type from array type
    IRType* elem_type = ir_type_create_primitive(IR_TYPE_I64);  // Default
    if (array_type_view.is_array()) {
        elem_type = const_cast<IRType*>(array_type_view.array_element_type().raw());
    } else if (array_type_view.is_pointer()) {
        elem_type = const_cast<IRType*>(array_type_view.pointee_type().raw());
    } else if (array_type_view && array_type_view.kind() == vj::IRTypeKindEnum::String) {
            // String indexing returns a one-character string in both the VM and native paths.
            IRType* string_type = ir_type_create_primitive(IR_TYPE_STRING);
            IRInstruction* inst = ir_inst_create(IR_STRING_GET, string_type);
            IRValue* result = ir_builder_create_temp(builder, string_type);
            inst->result = result;
            result->reg.def = inst;
            ir_inst_add_operand(inst, array);
            ir_inst_add_operand(inst, idx);
            ir_block_append_inst(builder->current_block, inst);
            return result;
    }

    // Create IR_ARRAY_GET instruction
    IRInstruction* inst = ir_inst_create(IR_ARRAY_GET, elem_type);
    IRValue* result = ir_builder_create_temp(builder, elem_type);
    inst->result = result;
    result->reg.def = inst;
    ir_inst_add_operand(inst, array);
    ir_inst_add_operand(inst, idx);
    ir_block_append_inst(builder->current_block, inst);

    return result;
}

static IRValue* ir_translate_imported_type_member_expr(IRBuilder* builder, ASTMemberExpr* member,
                                                       SymbolTable* symbols) {
    if (!builder || !member || !symbols || !member->object ||
        member->object->type != EXPR_MEMBER) {
        return nullptr;
    }

    ASTMemberExpr const* parent_member = &member->object->as.member;
    if (!parent_member->object || parent_member->object->type != EXPR_IDENTIFIER) {
        return nullptr;
    }

    char module_alias[256];
    size_t const alias_len = parent_member->object->as.identifier.length < sizeof(module_alias) - 1
                                 ? parent_member->object->as.identifier.length
                                 : sizeof(module_alias) - 1;
    memcpy(module_alias, parent_member->object->as.identifier.name, alias_len);
    module_alias[alias_len] = '\0';

    const Symbol* module_sym = symbol_table_lookup(symbols, module_alias);
    VJModule const* module = (module_sym && module_sym->kind == SYMBOL_MODULE)
                                 ? ir_resolve_module_symbol_module(builder, module_sym)
                                 : nullptr;
    SymbolTable const* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module);
    if (!module || !module_symbols) {
        if (module_sym && module_sym->kind == SYMBOL_MODULE && builder && builder->module_loader) {
            const char* loader_error =
                module_loader_get_error((VJModuleLoader*)builder->module_loader);
            if (loader_error && loader_error[0] != '\0') {
                ir_builder_set_error(builder, "Failed to resolve module member %s.%.*s.%.*s: %s",
                                     module_alias, (int)parent_member->member_length,
                                     parent_member->member, (int)member->member_length,
                                     member->member, loader_error);
            }
        }
        return nullptr;
    }

    Type* object_sem_type = ir_builder_get_semantic_expr_type(builder, member->object, symbols);
    Type const* resolved_object_sem_type = type_resolve(object_sem_type);
    if (!resolved_object_sem_type || !vj::TypeView(resolved_object_sem_type).as_struct()) {
        return nullptr;
    }

    const char* type_name = type_struct_name(resolved_object_sem_type);
    if (!type_name || type_name[0] == '\0') {
        return nullptr;
    }

    char qualified_name[512];
    int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", type_name,
                                 (int)member->member_length, member->member);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
        return nullptr;
    }

    const Symbol* imported_member = symbol_table_lookup(module_symbols, qualified_name);
    if (!imported_member) {
        return nullptr;
    }

    if (imported_member->kind == SYMBOL_ENUM_MEMBER) {
        return ir_builder_make_unit_variant(builder, imported_member);
    }

    if (imported_member->kind == SYMBOL_FUNCTION) {
        const char* module_origin =
            (module->resolved_path && module->resolved_path[0] != '\0')
                ? module->resolved_path
                : ir_module_symbol_origin(builder, module_sym);
        Symbol imported_view =
            ir_make_imported_function_symbol_view(imported_member, module_origin);
        return ir_builder_make_function_ref_from_symbol(builder, symbols, &imported_view,
                                                        module_origin, qualified_name);
    }

    return nullptr;
}

static const Symbol* ir_resolve_imported_type_member_symbol(IRBuilder* builder, ASTMemberExpr* member,
                                                      SymbolTable* symbols,
                                                      VJModule** out_module) {
    if (out_module) {
        *out_module = nullptr;
    }
    if (!builder || !member || !symbols || !member->object ||
        member->object->type != EXPR_MEMBER) {
        return nullptr;
    }

    ASTMemberExpr const* parent_member = &member->object->as.member;
    if (!parent_member->object || parent_member->object->type != EXPR_IDENTIFIER) {
        return nullptr;
    }

    char module_alias[256];
    size_t const alias_len = parent_member->object->as.identifier.length < sizeof(module_alias) - 1
                                 ? parent_member->object->as.identifier.length
                                 : sizeof(module_alias) - 1;
    memcpy(module_alias, parent_member->object->as.identifier.name, alias_len);
    module_alias[alias_len] = '\0';

    const Symbol* module_sym = symbol_table_lookup(symbols, module_alias);
    VJModule* module =
        (module_sym && module_sym->kind == SYMBOL_MODULE)
            ? ir_resolve_module_symbol_module(builder, module_sym)
            : nullptr;
    SymbolTable const* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module);
    if (!module || !module_symbols) {
        return nullptr;
    }

    Type* object_sem_type = ir_builder_get_semantic_expr_type(builder, member->object, symbols);
    Type const* resolved_object_sem_type = type_resolve(object_sem_type);
    if (!resolved_object_sem_type || !vj::TypeView(resolved_object_sem_type).as_struct()) {
        return nullptr;
    }

    const char* type_name = type_struct_name(resolved_object_sem_type);
    if (!type_name || type_name[0] == '\0') {
        return nullptr;
    }

    char qualified_name[512];
    int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", type_name,
                                 (int)member->member_length, member->member);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
        return nullptr;
    }

    const Symbol* imported_member = symbol_table_lookup(module_symbols, qualified_name);
    if (imported_member && out_module) {
        *out_module = module;
    }
    return imported_member;
}

static bool ir_try_report_missing_imported_type_member_expr(IRBuilder* builder,
                                                            ASTMemberExpr* member,
                                                            SymbolTable* symbols) {
    if (!builder || !member || !symbols || !member->object ||
        member->object->type != EXPR_MEMBER) {
        return false;
    }

    ASTMemberExpr const* parent_member = &member->object->as.member;
    if (!parent_member->object || parent_member->object->type != EXPR_IDENTIFIER) {
        return false;
    }

    char module_alias[256];
    size_t const alias_len = parent_member->object->as.identifier.length < sizeof(module_alias) - 1
                                 ? parent_member->object->as.identifier.length
                                 : sizeof(module_alias) - 1;
    memcpy(module_alias, parent_member->object->as.identifier.name, alias_len);
    module_alias[alias_len] = '\0';

    const Symbol* module_sym = symbol_table_lookup(symbols, module_alias);
    VJModule const* module = (module_sym && module_sym->kind == SYMBOL_MODULE)
                                 ? ir_resolve_module_symbol_module(builder, module_sym)
                                 : nullptr;
    SymbolTable const* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module);
    if (!module || !module_symbols) {
        return false;
    }

    Type* object_sem_type = ir_builder_get_semantic_expr_type(builder, member->object, symbols);
    Type const* resolved_object_sem_type = type_resolve(object_sem_type);
    if (!resolved_object_sem_type || !vj::TypeView(resolved_object_sem_type).as_struct()) {
        return false;
    }

    const char* type_name = type_struct_name(resolved_object_sem_type);
    if (!type_name || type_name[0] == '\0') {
        return false;
    }

    char qualified_name[512];
    int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", type_name,
                                 (int)member->member_length, member->member);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
        return false;
    }

    Symbol const* imported_member = symbol_table_lookup(module_symbols, qualified_name);
    if (imported_member) {
        return false;
    }

    ir_builder_set_error(builder, "Undefined imported module member %s.%.*s.%.*s", module_alias,
                         (int)parent_member->member_length, parent_member->member,
                         (int)member->member_length, member->member);
    return true;
}

static IRValue* translate_member_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTMemberExpr* member = &expr->as.member;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (member->object && member->member_length == 6 && memcmp(member->member, "length", 6) == 0) {
        const auto* object_type = type_resolve(ir_builder_get_semantic_expr_type(builder, member->object, symbols));
        if (object_type && vj::TypeView(object_type).kind() == vj::TypeKindEnum::Array) {
            auto* object = ir_builder_translate_expr(builder, member->object, symbols);
            if (!object) return nullptr;
            auto* length_type = ir_type_create_primitive(IR_TYPE_I64);
            if (!length_type) {
                ir_builder_set_error(builder, "Cannot allocate array length type");
                return nullptr;
            }
            auto* instruction = ir_inst_create(IR_ARRAY_LEN, length_type);
            if (!instruction) {
                vj_heap_free(length_type);
                ir_builder_set_error(builder, "Cannot allocate array length instruction");
                return nullptr;
            }
            ir_block_append_inst(builder->current_block, instruction);
            ir_inst_add_operand(instruction, object);
            auto* result = ir_builder_create_temp(builder, length_type);
            if (!result) {
                ir_builder_set_error(builder, "Cannot allocate array length result");
                return nullptr;
            }
            instruction->result = result;
            result->reg.def = instruction;
            return result;
        }
    }
#endif


    if (member->object && member->object->type == EXPR_IDENTIFIER) {
        ASTIdentifier const* ns_ident = &member->object->as.identifier;
        char ns_name[256];
        size_t const ns_len =
            ns_ident->length < sizeof(ns_name) - 1 ? ns_ident->length : sizeof(ns_name) - 1;
        memcpy(ns_name, ns_ident->name, ns_len);
        ns_name[ns_len] = '\0';

        const Symbol* ns_sym = symbol_table_lookup(symbols, ns_name);
        VJModule* module = ir_resolve_module_symbol_module(builder, ns_sym);
        if (module) {
            if (IRValue* module_value =
                    ir_build_module_variable_ref(builder, module, member->member,
                                                 member->member_length)) {
                return module_value;
            }

            VJModuleSymbol const* mod_sym =
                module_get_symbol(module, member->member, member->member_length);

            if (mod_sym && mod_sym->is_function && mod_sym->declaration &&
                mod_sym->declaration->type == DECL_FUNCTION) {
                ASTFuncDecl const* func_decl = &mod_sym->declaration->as.func;
                const Symbol* semantic_sym = nullptr;
                char member_name_buf[256];
                size_t const member_name_len = member->member_length < sizeof(member_name_buf) - 1
                                                   ? member->member_length
                                                   : sizeof(member_name_buf) - 1;
                memcpy(member_name_buf, member->member, member_name_len);
                member_name_buf[member_name_len] = '\0';

                IRType* func_ir_type = nullptr;
                if (SymbolTable const* module_symbols =
                        ir_module_semantic_symbols_for_lookup(builder, module)) {
                    semantic_sym = symbol_table_lookup(module_symbols, member_name_buf);
                    if (semantic_sym && semantic_sym->type && type_is_function(semantic_sym->type)) {
                        func_ir_type = ir_builder_ast_type_to_ir(builder, semantic_sym->type);
                    }
                }

                const char* module_origin =
                    (module->resolved_path && module->resolved_path[0] != '\0')
                        ? module->resolved_path
                        : ir_module_symbol_origin(builder, ns_sym);
                if (semantic_sym && semantic_sym->kind == SYMBOL_FUNCTION && module_origin &&
                    module_origin[0] != '\0') {
                    Symbol imported_view =
                        ir_make_imported_function_symbol_view(semantic_sym, module_origin);
                    IRValue* imported_ref = ir_builder_make_function_ref_from_symbol(
                        builder, symbols, &imported_view, module_origin, member_name_buf);
                    if (imported_ref) {
                        return imported_ref;
                    }
                }

                if (!vj::IRTypeView{func_ir_type}.is_function()) {
                    IRType* return_ir_type = ir_type_create_primitive(IR_TYPE_VOID);
                    if (func_decl->return_type_expr) {
                        IRType* resolved_return =
                            ir_builder_resolve_type_expr(builder, func_decl->return_type_expr);
                        if (resolved_return) {
                            return_ir_type = resolved_return;
                        }
                    } else if (func_decl->return_type && func_decl->return_type_length > 0) {
                        IRType* resolved_return = ir_builder_resolve_type_name(
                            builder, func_decl->return_type, func_decl->return_type_length);
                        if (resolved_return) {
                            return_ir_type = resolved_return;
                        }
                    }

                    IRType** param_ir_types = nullptr;
                    if (func_decl->param_count > 0) {
                        param_ir_types = static_cast<IRType**>(
                            vj_heap_calloc(func_decl->param_count, sizeof(IRType*)));
                        if (!param_ir_types) {
                            return nullptr;
                        }

                        for (size_t i = 0; i < func_decl->param_count; i++) {
                            ASTParam const* param = &func_decl->params[i];
                            IRType* param_ir = nullptr;
                            if (param->type_expr) {
                                param_ir = ir_builder_resolve_type_expr(builder, param->type_expr);
                            }
                            if (!param_ir && param->type_name && param->type_name_length > 0) {
                                param_ir = ir_builder_resolve_type_name(builder, param->type_name,
                                                                        param->type_name_length);
                            }
                            if (!param_ir) {
                                param_ir = ir_type_create_primitive(IR_TYPE_PTR);
                            }
                            param_ir_types[i] = param_ir;
                        }
                    }

                    func_ir_type = ir_type_create_function_ex(return_ir_type, param_ir_types,
                                                              func_decl->param_count,
                                                              func_decl->is_variadic);
                    vj_heap_free(param_ir_types);
                }

                IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
                if (!func_ref) {
                    return nullptr;
                }
                func_ref->kind = IR_VALUE_FUNCTION;
                func_ref->type = func_ir_type;

                char link_name_buf[1024];
                const char* link_name = ir_builder_format_function_link_name(
                    builder, module_origin, member_name_buf, link_name_buf,
                    sizeof(link_name_buf));
                func_ref->name = vj_heap_strdup(link_name ? link_name : member_name_buf);
                return func_ref;
            }
        } else if (ns_sym && ns_sym->kind == SYMBOL_MODULE && builder && builder->module_loader) {
            const char* loader_error =
                module_loader_get_error((VJModuleLoader*)builder->module_loader);
            if (loader_error && loader_error[0] != '\0') {
                ir_builder_set_error(builder, "Failed to resolve module member %s.%.*s: %s",
                                     ns_name, (int)member->member_length, member->member,
                                     loader_error);
                return nullptr;
            }
        }
    }

    if (IRValue* imported_type_member =
            ir_translate_imported_type_member_expr(builder, member, symbols)) {
        return imported_type_member;
    }
    if (builder && builder->has_error) {
        return nullptr;
    }
    if (ir_try_report_missing_imported_type_member_expr(builder, member, symbols)) {
        return nullptr;
    }

    // Check if this is an enum variant access (Type::Variant)
    if (member->object && member->object->type == EXPR_IDENTIFIER) {
        ASTIdentifier const* type_ident = &member->object->as.identifier;
        char type_name[256];
        size_t const type_len =
            type_ident->length < sizeof(type_name) - 1 ? type_ident->length : sizeof(type_name) - 1;
        memcpy(type_name, type_ident->name, type_len);
        type_name[type_len] = '\0';

        // Construct qualified variant name
        char qualified_name[512];
        int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", type_name,
                                     (int)member->member_length, member->member);
        if (written > 0 && (size_t)written < sizeof(qualified_name)) {
            Symbol const* variant_sym = symbol_table_lookup(symbols, qualified_name);
            if (variant_sym && variant_sym->kind == SYMBOL_ENUM_MEMBER) {
                // Unit variants are values with the same tagged representation as
                // payload-bearing variants; preserve the owner type at runtime.
                return ir_builder_make_unit_variant(builder, variant_sym);
            }
        }
    }

    Type* semantic_object_type = ir_builder_get_semantic_expr_type(builder, member->object, symbols);
    Type* resolved_object_type = type_resolve(semantic_object_type);
    size_t union_field_index = 0;
    Type* union_field_type = nullptr;
    const bool semantic_union_receiver = ir_union_common_field_layout(
        resolved_object_type, member->member, member->member_length,
        &union_field_index, &union_field_type);
    IRType const* semantic_object_ir_type = nullptr;
    const bool semantic_struct_receiver =
        resolved_object_type &&
        vj::TypeView(resolved_object_type).kind() == vj::TypeKindEnum::Struct;
    const bool nullable_struct_receiver =
        semantic_struct_receiver && type_is_nullable(resolved_object_type);
    if (semantic_struct_receiver) {
        // Nullable non-interface values use the Any storage ABI, but a nullable
        // struct still has a concrete field layout. Recover that layout without
        // mutating the shared semantic type so member access remains a typed
        // object access instead of falling through to the JSON runtime.
        uint32_t const saved_flags = resolved_object_type->flags;
        resolved_object_type->flags &= ~TYPE_FLAG_NULLABLE;
        semantic_object_ir_type = ir_builder_ast_type_to_ir(builder, resolved_object_type);
        resolved_object_type->flags = saved_flags;
    }
    if (resolved_object_type &&
        (vj::TypeView(resolved_object_type).kind() == vj::TypeKindEnum::Any ||
         vj::TypeView(resolved_object_type).kind() == vj::TypeKindEnum::Object) &&
        !semantic_object_ir_type && !semantic_union_receiver) {
        IRValue* object = ir_builder_translate_expr(builder, member->object, symbols);
        if (!object) {
            return nullptr;
        }
        const Symbol* getter = symbol_table_lookup(symbols, "_json_object_get_value");
        if (!getter || getter->kind != SYMBOL_FUNCTION) {
            ir_builder_set_error(builder, "JSON object member runtime contract is unavailable");
            return nullptr;
        }
        IRValue* function = ir_builder_make_function_ref_from_symbol(
            builder, symbols, getter, nullptr, "_json_object_get_value");
        if (!function) {
            ir_builder_set_error(builder, "Unable to resolve JSON object member runtime");
            return nullptr;
        }
        IRValue* key = ir_builder_get_or_create_string(builder, member->member,
                                                        member->member_length);
        IRValue* args[2] = {object, key};
        return build_call(builder, function, args, 2, false);
    }

    // Translate object expression
    IRValue* object = ir_builder_translate_expr(builder, member->object, symbols);
    if (!object) {
        return nullptr;
    }

    // Runtime ANY values are always dynamic JSON objects. Prefer the JSON
    // member getter even when semantic metadata incorrectly reports STRUCT
    // (e.g. object-literal shape leaking across module cache rebuilds).
    auto const dynamic_object_type_view = vj::IRValueView{object}.type();
    if (dynamic_object_type_view &&
        dynamic_object_type_view.kind() == vj::IRTypeKindEnum::Any &&
        !nullable_struct_receiver && !semantic_union_receiver) {
        const Symbol* getter = symbol_table_lookup(symbols, "_json_object_get_value");
        if (!getter || getter->kind != SYMBOL_FUNCTION) {
            ir_builder_set_error(builder, "JSON object member runtime contract is unavailable");
            return nullptr;
        }
        IRValue* function = ir_builder_make_function_ref_from_symbol(
            builder, symbols, getter, nullptr, "_json_object_get_value");
        if (!function) {
            ir_builder_set_error(builder, "Unable to resolve JSON object member runtime");
            return nullptr;
        }
        IRValue* key = ir_builder_get_or_create_string(builder, member->member,
                                                        member->member_length);
        IRValue* args[2] = {object, key};
        return build_call(builder, function, args, 2, false);
    }

    if (nullable_struct_receiver && semantic_object_ir_type &&
        vj::IRTypeView{semantic_object_ir_type}.is_struct() &&
        vj::IRValueView{object}.type().kind() == vj::IRTypeKindEnum::Any) {
        // The runtime value remains the same opaque object handle. The cast only
        // carries the recovered semantic struct layout to IR_STRUCT_GET so the
        // native backend can select the typed-object shape-guard path.
        IRInstruction* cast = ir_inst_create(IR_CAST,
                                             const_cast<IRType*>(semantic_object_ir_type));
        IRValue* typed_object = ir_builder_create_temp(
            builder, const_cast<IRType*>(semantic_object_ir_type));
        if (!cast || !typed_object) {
            return nullptr;
        }
        cast->result = typed_object;
        typed_object->reg.def = cast;
        ir_inst_add_operand(cast, object);
        ir_block_append_inst(builder->current_block, cast);
        object = typed_object;
    }

    // Get field type from struct type
    IRType* field_type = ir_type_create_primitive(IR_TYPE_I64);  // Default
    size_t field_index = 0;
    bool field_found = false;
    if (semantic_union_receiver) {
        field_index = union_field_index;
        field_type = union_field_type ? ir_builder_ast_type_to_ir(builder, union_field_type)
                                      : ir_type_create_primitive(IR_TYPE_ANY);
        field_found = field_type != nullptr;
    }

    IRType const* object_type = semantic_object_ir_type ? semantic_object_ir_type : object->type;
    auto object_type_view = vj::IRTypeView{object_type};
    if (object_type_view.is_pointer() && object_type_view.pointee_type().is_struct()) {
        object = build_load(builder, object);
        if (!object) {
            return nullptr;
        }
        object_type = object->type;
        object_type_view = vj::IRTypeView{object_type};
    }
    if (!object_type_view.is_struct() && member->object) {
        object_type = ir_builder_get_expr_type(builder, member->object, symbols);
        object_type_view = vj::IRTypeView{object_type};
    }

    if (object_type_view.is_struct()) {
        // Look up field by name in struct type
        auto const field_names = object_type_view.struct_field_names();
        auto const field_types = object_type_view.struct_fields();
        for (size_t i = 0; i < field_names.size() && i < field_types.size(); i++) {
            if (field_names[i]) {
                if (strlen(field_names[i]) == member->member_length &&
                    strncmp(field_names[i], member->member,
                            member->member_length) == 0) {
                    field_type = field_types[i];
                    field_index = i;
                    field_found = true;
                    break;
                }
            }
        }
    }

    // Fallback: recover field index from semantic type when IR field metadata is incomplete.
    if (!field_found && member->object) {
        Type* obj_sem_type = ir_builder_get_semantic_expr_type(builder, member->object, symbols);
        Type const* resolved_obj_sem_type =
            ir_builder_enrich_struct_type_metadata(builder, symbols, obj_sem_type);
        const auto resolved_obj_fields =
            resolved_obj_sem_type &&
                    vj::TypeView(resolved_obj_sem_type).kind() == vj::TypeKindEnum::Struct
                ? vj::TypeView(resolved_obj_sem_type).struct_fields()
                : std::span<const TypeField>{};
        if (!resolved_obj_fields.empty()) {
            for (size_t i = 0; i < resolved_obj_fields.size(); i++) {
                const TypeField& f = resolved_obj_fields[i];
                if (f.name && f.name_length == member->member_length &&
                    strncmp(f.name, member->member, member->member_length) == 0) {
                    field_index = i;
                    if (f.type) {
                        field_type = ir_builder_ast_type_to_ir(builder, f.type);
                    }
                    field_found = true;
                    break;
                }
            }
        }
    }

    // Imported parameter/local symbol typing can occasionally lose one level of
    // struct-field metadata during on-demand helper compilation. Fall back to
    // the identifier's symbol type and imported symbol type directly before
    // giving up on member resolution.
    if (!field_found && member->object && member->object->type == EXPR_IDENTIFIER) {
        char object_name[256];
        size_t const object_len = member->object->as.identifier.length < sizeof(object_name) - 1
                                      ? member->object->as.identifier.length
                                      : sizeof(object_name) - 1;
        memcpy(object_name, member->object->as.identifier.name, object_len);
        object_name[object_len] = '\0';

        const Symbol* object_sym = symbol_table_lookup(symbols, object_name);
        if (!object_sym) {
            if (Scope const* global_scope = symbol_table_global_scope(symbols)) {
                object_sym = symbol_table_lookup_in_scope(global_scope, object_name);
            }
        }

        // NOLINTNEXTLINE(misc-const-correctness): metadata enrichment requires mutable Type* candidates.
        Type* candidate_types[2] = {nullptr, nullptr};
        candidate_types[0] = object_sym ? object_sym->type : nullptr;
        candidate_types[1] = object_sym ? ir_builder_try_get_imported_symbol_type(builder, object_sym)
                                        : nullptr;

        for (size_t type_idx = 0; !field_found && type_idx < 2; type_idx++) {
            // NOLINTNEXTLINE(misc-const-correctness): metadata enrichment requires a mutable Type*.
            Type* resolved_candidate =
                ir_builder_enrich_struct_type_metadata(builder, symbols, candidate_types[type_idx]);
            const auto candidate_fields =
                resolved_candidate &&
                        vj::TypeView(resolved_candidate).kind() == vj::TypeKindEnum::Struct
                    ? vj::TypeView(resolved_candidate).struct_fields()
                    : std::span<const TypeField>{};
            if (candidate_fields.empty()) {
                continue;
            }

            for (size_t i = 0; i < candidate_fields.size(); i++) {
                const TypeField& f = candidate_fields[i];
                if (f.name && f.name_length == member->member_length &&
                    strncmp(f.name, member->member, member->member_length) == 0) {
                    field_index = i;
                    if (f.type) {
                        field_type = ir_builder_ast_type_to_ir(builder, f.type);
                    }
                    field_found = true;
                    break;
                }
            }
        }
    }

    if (!field_found && builder->current_struct_name && builder->current_struct_name[0] != '\0') {
        const Symbol* owner_sym = symbol_table_lookup(symbols, builder->current_struct_name);
        ASTStructDecl const* owner_decl =
            owner_sym ? ir_builder_get_symbol_struct_decl(owner_sym) : nullptr;
        if (owner_decl) {
            for (size_t i = 0; i < owner_decl->field_count; i++) {
                ASTStructFieldDecl const* owner_field = &owner_decl->fields[i];
                if (owner_field->name_length == member->member_length &&
                    strncmp(owner_field->name, member->member, member->member_length) == 0) {
                    field_index = i;
                    Type const* owner_type = owner_sym ? type_resolve(owner_sym->type) : nullptr;
                    const auto owner_fields =
                        owner_type && vj::TypeView(owner_type).kind() == vj::TypeKindEnum::Struct
                            ? vj::TypeView(owner_type).struct_fields()
                            : std::span<const TypeField>{};
                    if (i < owner_fields.size() && owner_fields[i].type) {
                        Type* owner_field_type = owner_fields[i].type;
                        const auto owner_field_kind = vj::TypeView(owner_field_type).kind();
                        if (owner_field_kind == vj::TypeKindEnum::Var ||
                            owner_field_kind == vj::TypeKindEnum::Union) {
                            field_type = ir_type_create_primitive(IR_TYPE_ANY);
                        } else {
                            field_type = ir_builder_ast_type_to_ir(builder, owner_field_type);
                        }
                    }
                    field_found = true;
                    break;
                }
            }
        }
    }

    if (builder->current_struct_name && builder->current_struct_name[0] != '\0') {
        const Symbol* owner_sym = symbol_table_lookup(symbols, builder->current_struct_name);
        ASTStructDecl const* owner_decl =
            owner_sym ? ir_builder_get_symbol_struct_decl(owner_sym) : nullptr;
        if (owner_decl) {
            for (size_t i = 0; i < owner_decl->field_count; i++) {
                ASTStructFieldDecl const* owner_field = &owner_decl->fields[i];
                if (owner_field->name_length == member->member_length &&
                    strncmp(owner_field->name, member->member, member->member_length) == 0 &&
                    owner_field->type_expr &&
                    (owner_field->type_expr->kind == AST_TYPE_NULLABLE ||
                     owner_field->type_expr->kind == AST_TYPE_UNION ||
                     owner_field->type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
                    field_type = ir_type_create_primitive(IR_TYPE_ANY);
                    break;
                }
            }
        }
    }

    if (!field_found) {
        if (!builder->has_error) {
            ir_builder_set_error(builder, "cannot resolve struct field '%.*s'",
                                (int)member->member_length, member->member);
        }
        return nullptr;
    }

    // Create IR_STRUCT_GET instruction
    IRInstruction* inst = ir_inst_create(IR_STRUCT_GET, field_type);
    IRValue* result = ir_builder_create_temp(builder, field_type);
    inst->result = result;
    result->reg.def = inst;
    ir_inst_add_operand(inst, object);

    // Add field index as a constant operand
    IRValue* idx_val = ir_value_create_const_int((int64_t)field_index, IR_TYPE_I64);
    ir_inst_add_operand(inst, idx_val);

    ir_block_append_inst(builder->current_block, inst);

    return result;
}

/**
 * Translate scope access expression (:: operator)
 * Handles: module::function, Type::Variant, Type::CONSTANT
 */
static IRValue* translate_scope_access_expr(IRBuilder* builder, ASTExpr* expr,
                                            SymbolTable* symbols) {
    ASTScopeExpr const* scope = &expr->as.scope;

    // Check if the object is an identifier (namespace or type name)
    if (scope->object && scope->object->type == EXPR_IDENTIFIER) {
        ASTIdentifier const* ns_ident = &scope->object->as.identifier;
        char ns_name[256];
        size_t const ns_len =
            ns_ident->length < sizeof(ns_name) - 1 ? ns_ident->length : sizeof(ns_name) - 1;
        memcpy(ns_name, ns_ident->name, ns_len);
        ns_name[ns_len] = '\0';
        const Symbol* ns_sym = symbol_table_lookup(symbols, ns_name);
        VJModule* resolved_module =
            (ns_sym && ns_sym->kind == SYMBOL_MODULE)
                ? ir_resolve_module_symbol_module(builder, ns_sym)
                : nullptr;
        const bool imported_module_namespace =
            (ns_sym != nullptr) && ns_sym->kind == SYMBOL_MODULE &&
            (ir_module_symbol_has_loader_error(builder, ns_sym) ||
             ((ns_sym->module != nullptr) &&
              !ir_module_ready_for_lookup(ns_sym->module)));

        // Build qualified name: namespace::member
        char qualified_name[512];
        int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", ns_name,
                                     (int)scope->name_length, scope->name);
        if (!resolved_module && !imported_module_namespace && written > 0 &&
            (size_t)written < sizeof(qualified_name)) {
            // First, check if it's an enum variant
            Symbol const* variant_sym = symbol_table_lookup(symbols, qualified_name);
            if (variant_sym && variant_sym->kind == SYMBOL_ENUM_MEMBER) {
                // Unit variants are values with the same tagged representation as
                // payload-bearing variants; preserve the owner type at runtime.
                return ir_builder_make_unit_variant(builder, variant_sym);
            }

            // Check if it's a function (qualified name or method)
            const Symbol* func_sym = symbol_table_lookup(symbols, qualified_name);
            if (func_sym && func_sym->kind == SYMBOL_FUNCTION) {
                const Symbol* ns_sym = symbol_table_lookup(symbols, ns_name);
                const char* module_origin = ir_function_symbol_origin(
                    builder, symbols, func_sym, ir_module_symbol_origin(builder, ns_sym));
                Symbol imported_view = ir_make_imported_function_symbol_view(func_sym, module_origin);
                char member_name[256];
                size_t const member_len = scope->name_length < sizeof(member_name) - 1
                                              ? scope->name_length
                                              : sizeof(member_name) - 1;
                memcpy(member_name, scope->name, member_len);
                member_name[member_len] = '\0';
                IRValue* func_ref = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, &imported_view, module_origin, member_name);
                if (func_ref) {
                    return func_ref;
                }
            }
        }

        // Check if namespace is a module symbol
        if (ns_sym && ns_sym->kind == SYMBOL_MODULE) {
            // Module namespace - look up the member directly as a function
            // The VM will resolve it by name when called
            char member_name[256];
            size_t const mem_len = scope->name_length < sizeof(member_name) - 1
                                       ? scope->name_length
                                       : sizeof(member_name) - 1;
            memcpy(member_name, scope->name, mem_len);
            member_name[mem_len] = '\0';

            VJModule* module = resolved_module;
            if (module) {
                IRValue* module_value =
                    ir_build_module_variable_ref(builder, module, member_name, mem_len);
                if (module_value) {
                    return module_value;
                }
            }

            Symbol resolved_member_view = {};
            const Symbol* func_sym = ir_resolve_module_member_symbol(
                builder, ns_sym, member_name, symbols, &resolved_member_view);
            if (func_sym && func_sym->kind == SYMBOL_FUNCTION) {
                const char* module_origin = ir_function_symbol_origin(
                    builder, symbols, func_sym, ir_module_symbol_origin(builder, ns_sym));
                Symbol imported_view = ir_make_imported_function_symbol_view(func_sym, module_origin);
                return ir_builder_make_function_ref_from_symbol(builder, symbols, &imported_view,
                                                                module_origin,
                                                                member_name);
            }

            if (builder && builder->module_loader) {
                const char* loader_error =
                    module_loader_get_error((VJModuleLoader*)builder->module_loader);
                if (loader_error && loader_error[0] != '\0') {
                    ir_builder_set_error(builder,
                                         "Cannot resolve module member function reference %s.%s: %s",
                                         ns_name, member_name, loader_error);
                    return nullptr;
                }
            }

            ir_builder_set_error(builder, "Cannot resolve module scope access %s::%s",
                                 ns_name, member_name);
            return nullptr;
        }
    }

    if (scope->object && scope->object->type == EXPR_SCOPE_ACCESS) {
        ASTScopeExpr const* parent_scope = &scope->object->as.scope;
        if (parent_scope->object && parent_scope->object->type == EXPR_IDENTIFIER) {
            char module_alias[256];
            size_t const alias_len =
                parent_scope->object->as.identifier.length < sizeof(module_alias) - 1
                    ? parent_scope->object->as.identifier.length
                    : sizeof(module_alias) - 1;
            memcpy(module_alias, parent_scope->object->as.identifier.name, alias_len);
            module_alias[alias_len] = '\0';

            char local_qualified_name[512];
            int const local_written =
                snprintf(local_qualified_name, sizeof(local_qualified_name), "%s::%.*s::%.*s",
                         module_alias, (int)parent_scope->name_length, parent_scope->name,
                         (int)scope->name_length, scope->name);
            if (local_written > 0 && (size_t)local_written < sizeof(local_qualified_name)) {
                const Symbol* local_symbol = symbol_table_lookup(symbols, local_qualified_name);
                if (local_symbol && local_symbol->kind == SYMBOL_FUNCTION) {
                    char member_name[256];
                    size_t const member_len = scope->name_length < sizeof(member_name) - 1
                                                  ? scope->name_length
                                                  : sizeof(member_name) - 1;
                    memcpy(member_name, scope->name, member_len);
                    member_name[member_len] = '\0';
                    IRValue* local_ref = ir_builder_make_function_ref_from_symbol(
                        builder, symbols, local_symbol, nullptr, member_name);
                    if (local_ref) {
                        return local_ref;
                    }
                }
            }

            const Symbol* module_sym = symbol_table_lookup(symbols, module_alias);
            if (module_sym && module_sym->kind == SYMBOL_MODULE) {
                VJModule* module = ir_resolve_module_symbol_module(builder, module_sym);
                if (!module && builder && builder->module_loader) {
                    const char* loader_error =
                        module_loader_get_error((VJModuleLoader*)builder->module_loader);
                    if (loader_error && loader_error[0] != '\0') {
                        ir_builder_set_error(
                            builder,
                            "Cannot resolve module scope access %s::%.*s::%.*s: %s",
                            module_alias, (int)parent_scope->name_length, parent_scope->name,
                            (int)scope->name_length, scope->name, loader_error);
                        return nullptr;
                    }
                }
                if (SymbolTable* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module)) {
                    char qualified_name[512];
                    int const written =
                        snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                                 (int)parent_scope->name_length, parent_scope->name,
                                 (int)scope->name_length, scope->name);
                    if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                        const Symbol* chained_sym = symbol_table_lookup(module_symbols, qualified_name);
                        if (chained_sym && chained_sym->kind == SYMBOL_ENUM_MEMBER) {
                            return ir_builder_make_unit_variant(builder, chained_sym);
                        }
                        if (chained_sym && chained_sym->kind == SYMBOL_FUNCTION) {
                            const char* module_origin = ir_function_symbol_origin(
                                builder, module_symbols, chained_sym,
                                ir_module_symbol_origin(builder, module_sym));
                            Symbol imported_view =
                                ir_make_imported_function_symbol_view(chained_sym, module_origin);
                            IRValue* func_ref = ir_builder_make_function_ref_from_symbol(
                                builder, module_symbols, &imported_view, module_origin,
                                qualified_name);
                            if (func_ref) {
                                return func_ref;
                            }
                        }
                    }
                }

                VJModuleSymbol const* exported_type =
                    module_get_symbol(module, parent_scope->name, parent_scope->name_length);
                if (exported_type && exported_type->is_type &&
                    exported_type->origin_module_path && builder->module_loader) {
                    VJModule const* owner = module_loader_get_ready_module(
                        static_cast<VJModuleLoader*>(builder->module_loader),
                        exported_type->origin_module_path);
                    SymbolTable const* owner_symbols =
                        ir_module_semantic_symbols_for_lookup(builder, owner);
                    const char* owner_type_name = exported_type->link_name
                                                      ? exported_type->link_name
                                                      : exported_type->name;
                    if (owner_symbols && owner_type_name) {
                        char owner_qualified_name[512];
                        int const written =
                            snprintf(owner_qualified_name, sizeof(owner_qualified_name), "%s::%.*s",
                                     owner_type_name, (int)scope->name_length, scope->name);
                        if (written > 0 &&
                            (size_t)written < sizeof(owner_qualified_name)) {
                            Symbol const* owner_member =
                                symbol_table_lookup(owner_symbols, owner_qualified_name);
                            if (owner_member && owner_member->kind == SYMBOL_ENUM_MEMBER) {
                                return ir_builder_make_unit_variant(builder, owner_member);
                            }
                        }
                    }
                }

                ir_builder_set_error(builder, "Cannot resolve module scope access %s::%.*s::%.*s",
                                     module_alias, (int)parent_scope->name_length,
                                     parent_scope->name, (int)scope->name_length, scope->name);
                return nullptr;
            }
        }
    }

    // Fallback: try to handle as chained access or error
    ir_builder_set_error(builder, "Cannot resolve scope access expression");
    return nullptr;
}

static bool ir_writeback_nested_lvalue(IRBuilder* builder, ASTExpr* target, IRValue* value,
                                       SymbolTable* symbols) {
    if (!builder || !target || !value || !symbols) {
        return false;
    }

    if (target->type == EXPR_MEMBER) {
        ASTMemberExpr const* member = &target->as.member;
        IRValue* object = ir_builder_translate_expr(builder, member->object, symbols);
        if (!object || !object->type) {
            return false;
        }

        auto const object_type_view = vj::IRValueView{object}.type();
        if (object_type_view.is_struct()) {
            size_t field_index = SIZE_MAX;
            auto const field_names = object_type_view.struct_field_names();
            for (size_t i = 0; i < field_names.size(); i++) {
                const char* field_name = field_names[i];
                if (field_name && strlen(field_name) == member->member_length &&
                    strncmp(field_name, member->member, member->member_length) == 0) {
                    field_index = i;
                    break;
                }
            }
            if (field_index == SIZE_MAX) {
                ir_builder_set_error(builder, "Nested struct member writeback field is unavailable: %.*s",
                                     (int)member->member_length, member->member);
                return false;
            }
            IRInstruction* set_inst = ir_inst_create(
                IR_STRUCT_SET, ir_type_create_primitive(IR_TYPE_VOID));
            ir_inst_add_operand(set_inst, object);
            ir_inst_add_operand(set_inst,
                                ir_value_create_const_int((int64_t)field_index, IR_TYPE_I64));
            ir_inst_add_operand(set_inst, value);
            ir_block_append_inst(builder->current_block, set_inst);
            if (member->object->type == EXPR_MEMBER || member->object->type == EXPR_INDEX) {
                return ir_writeback_nested_lvalue(builder, member->object, object, symbols);
            }
            return true;
        }

        if (!object_type_view || object_type_view.kind() != vj::IRTypeKindEnum::Any) {
            return false;
        }
        const Symbol* setter = symbol_table_lookup(symbols, "_json_object_set_value");
        if (!setter || setter->kind != SYMBOL_FUNCTION) {
            ir_builder_set_error(builder, "Nested JSON member writeback contract is unavailable");
            return false;
        }
        IRValue* setter_fn = ir_builder_make_function_ref_from_symbol(
            builder, symbols, setter, nullptr, "_json_object_set_value");
        if (!setter_fn) {
            ir_builder_set_error(builder, "Unable to resolve nested JSON member writeback");
            return false;
        }
        IRValue* key = ir_builder_get_or_create_string(builder, member->member,
                                                        member->member_length);
        IRValue* args[3] = {object, key, value};
        build_call(builder, setter_fn, args, 3, true);
        if (member->object->type == EXPR_MEMBER || member->object->type == EXPR_INDEX) {
            return ir_writeback_nested_lvalue(builder, member->object, object, symbols);
        }
        return true;
    }

    if (target->type == EXPR_INDEX) {
        ASTIndexExpr const* index = &target->as.index;
        IRValue* parent = ir_builder_translate_expr(builder, index->array, symbols);
        IRValue* key = ir_builder_translate_expr(builder, index->index, symbols);
        if (!parent || !key) {
            return false;
        }

        auto const parent_type_view = vj::IRValueView{parent}.type();
        if (parent_type_view && parent_type_view.kind() == vj::IRTypeKindEnum::Any) {
            Type const* semantic_index_type =
                type_resolve(ir_builder_get_semantic_expr_type(builder, index->index, symbols));
            const char* setter_name = nullptr;
        if ((semantic_index_type &&
             vj::TypeView(semantic_index_type).kind() == vj::TypeKindEnum::String) ||
            (index->index && index->index->type == EXPR_STRING)) {
                setter_name = "_json_object_set_value";
        } else if ((semantic_index_type &&
                    vj::TypeView(semantic_index_type).kind() == vj::TypeKindEnum::Int) ||
                       (index->index && index->index->type == EXPR_INTEGER)) {
                setter_name = "_json_array_set_value";
            }
            if (!setter_name) {
                ir_builder_set_error(builder,
                                     "Nested JSON index writeback requires a string or integer key");
                return false;
            }
            const Symbol* setter = symbol_table_lookup(symbols, setter_name);
            if (!setter || setter->kind != SYMBOL_FUNCTION) {
                ir_builder_set_error(builder, "Nested JSON index writeback contract is unavailable");
                return false;
            }
            IRValue* setter_fn = ir_builder_make_function_ref_from_symbol(
                builder, symbols, setter, nullptr, setter_name);
            if (!setter_fn) {
                ir_builder_set_error(builder, "Unable to resolve nested JSON index writeback");
                return false;
            }
            IRValue* args[3] = {parent, key, value};
            build_call(builder, setter_fn, args, 3, true);
        } else if (parent_type_view.is_array()) {
            IRInstruction* set_inst = ir_inst_create(
                IR_ARRAY_SET, ir_type_create_primitive(IR_TYPE_VOID));
            ir_inst_add_operand(set_inst, parent);
            ir_inst_add_operand(set_inst, key);
            ir_inst_add_operand(set_inst, value);
            ir_block_append_inst(builder->current_block, set_inst);
        } else {
            return false;
        }

        if (index->array->type == EXPR_MEMBER || index->array->type == EXPR_INDEX) {
            return ir_writeback_nested_lvalue(builder, index->array, parent, symbols);
        }
        return true;
    }

    return false;
}

static IRValue* translate_assignment_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTAssignExpr const* assign = &expr->as.assign;
    ASTTokenKind const assign_op = assign->op;
    constexpr ASTTokenKind TOKEN_ASSIGN = ASTTokenKind::ASSIGN;
    constexpr ASTTokenKind TOKEN_PLUS_ASSIGN = ASTTokenKind::PLUS_ASSIGN;
    constexpr ASTTokenKind TOKEN_MINUS_ASSIGN = ASTTokenKind::MINUS_ASSIGN;
    constexpr ASTTokenKind TOKEN_STAR_ASSIGN = ASTTokenKind::STAR_ASSIGN;
    constexpr ASTTokenKind TOKEN_SLASH_ASSIGN = ASTTokenKind::SLASH_ASSIGN;
    constexpr ASTTokenKind TOKEN_MODULO_ASSIGN = ASTTokenKind::MODULO_ASSIGN;

    // Evaluate RHS
    IRValue* rhs = ir_builder_translate_expr(builder, assign->value, symbols);
    if (!rhs) {
        return nullptr;
    }
    rhs = materialize_aggregate_call_result(builder, assign->value, rhs, "assign.struct");
    if (!rhs) {
        return nullptr;
    }

    // Handle simple variable assignment
    if (assign->target->type == EXPR_IDENTIFIER) {
        ASTIdentifier const* ident = &assign->target->as.identifier;

        // Create null-terminated copy of identifier name
        char name_buf[256];
        size_t const len =
            ident->length < sizeof(name_buf) - 1 ? ident->length : sizeof(name_buf) - 1;
        memcpy(name_buf, ident->name, len);
        name_buf[len] = '\0';

        const Symbol* sym = ident->checked_binding;
        if (!sym) sym = symbol_table_lookup(symbols, name_buf);

        IRValue* checked_slot = ident->checked_binding
            ? ir_builder_get_symbol_value(builder, ident->checked_binding) : nullptr;
        if (checked_slot &&
            !ir_capture_value_belongs_to_function(checked_slot, builder->current_function)) {
            checked_slot = nullptr;
        }

        // If we're inside a closure, check whether this variable is a captured
        // upvalue.  Reads already use IR_LOAD_CAPTURE; writes must use
        // IR_STORE_CAPTURE so the mutation is visible outside the closure.
        if (!checked_slot && builder->current_function && builder->current_function->is_closure &&
            builder->current_function->capture_names) {
            for (size_t ci = 0; ci < builder->current_function->capture_count; ci++) {
                if (ir_capture_matches(builder, builder->current_function, ci, ident->checked_binding)) {
                    // If the captured variable is a global, write to it directly.
                    // The closed-upvalue snapshot would not be seen by the outer code.
                    IRValue* outer_global = ir_builder_get_symbol_value(builder, sym);
                    if (outer_global && outer_global->kind == IR_VALUE_GLOBAL) {
                        IRValue* final_gval = rhs;
                        if (assign_op != TOKEN_ASSIGN) {
                            // Compound assignment: read current global value first
                            IRValue* lhs_g = build_load(builder, outer_global);
                            switch (assign_op) {
                                case TOKEN_PLUS_ASSIGN:
                                    final_gval = build_binop(builder, IR_ADD, lhs_g, rhs);
                                    break;
                                case TOKEN_MINUS_ASSIGN:
                                    final_gval = build_binop(builder, IR_SUB, lhs_g, rhs);
                                    break;
                                case TOKEN_STAR_ASSIGN:
                                    final_gval = build_binop(builder, IR_MUL, lhs_g, rhs);
                                    break;
                                case TOKEN_SLASH_ASSIGN:
                                    final_gval = build_binop(builder, IR_DIV, lhs_g, rhs);
                                    break;
                                case TOKEN_MODULO_ASSIGN:
                                    final_gval = build_binop(builder, IR_MOD, lhs_g, rhs);
                                    break;
                                default:
                                    ir_builder_set_error(
                                        builder,
                                        "Unsupported compound assignment in closure global");
                                    return nullptr;
                            }
                        }
                        build_store(builder, final_gval, outer_global);
                        return final_gval;
                    }

                    // Compound assignment: load old value via IR_LOAD_CAPTURE first
                    IRValue* final_value = rhs;
                    if (assign_op != TOKEN_ASSIGN) {
                        IRType* cap_type = builder->current_function->capture_types
                                               ? builder->current_function->capture_types[ci]
                                               : ir_type_create_primitive(IR_TYPE_I64);
                        IRInstruction* load_inst = ir_inst_create(IR_LOAD_CAPTURE, cap_type);
                        IRValue* idx_val = ir_value_create_const_int((int64_t)ci, IR_TYPE_I64);
                        ir_inst_add_operand(load_inst, idx_val);
                        IRValue* lhs = ir_builder_create_temp(builder, cap_type);
                        load_inst->result = lhs;
                        lhs->reg.def = load_inst;
                        ir_block_append_inst(builder->current_block, load_inst);

                        switch (assign_op) {
                            case TOKEN_PLUS_ASSIGN:
                                final_value = build_binop(builder, IR_ADD, lhs, rhs);
                                break;
                            case TOKEN_MINUS_ASSIGN:
                                final_value = build_binop(builder, IR_SUB, lhs, rhs);
                                break;
                            case TOKEN_STAR_ASSIGN:
                                final_value = build_binop(builder, IR_MUL, lhs, rhs);
                                break;
                            case TOKEN_SLASH_ASSIGN:
                                final_value = build_binop(builder, IR_DIV, lhs, rhs);
                                break;
                            case TOKEN_MODULO_ASSIGN:
                                final_value = build_binop(builder, IR_MOD, lhs, rhs);
                                break;
                            default:
                                ir_builder_set_error(builder,
                                                     "Unsupported compound assignment operator");
                                return nullptr;
                        }
                    }

                    // Emit IR_STORE_CAPTURE to write back into the upvalue slot
                    IRInstruction* store_inst = ir_inst_create(IR_STORE_CAPTURE, nullptr);
                    IRValue* idx_val = ir_value_create_const_int((int64_t)ci, IR_TYPE_I64);
                    ir_inst_add_operand(store_inst, idx_val);
                    ir_inst_add_operand(store_inst, final_value);
                    ir_block_append_inst(builder->current_block, store_inst);
                    return final_value;
                }
            }
        }

        IRValue* local_ptr = checked_slot;
        if (!local_ptr) local_ptr = ir_builder_get_local_var(builder, name_buf);
        if (local_ptr &&
            !ir_capture_value_belongs_to_function(local_ptr, builder->current_function)) {
            local_ptr = nullptr;
        }
        if (local_ptr && vj::IRValueView{local_ptr}.type().is_pointer()) {
            IRValue* final_value = rhs;
            if (assign_op != TOKEN_ASSIGN) {
                IRValue* lhs = build_load(builder, local_ptr);
                switch (assign_op) {
                    case TOKEN_PLUS_ASSIGN:
                        final_value = build_binop(builder, IR_ADD, lhs, rhs);
                        break;
                    case TOKEN_MINUS_ASSIGN:
                        final_value = build_binop(builder, IR_SUB, lhs, rhs);
                        break;
                    case TOKEN_STAR_ASSIGN:
                        final_value = build_binop(builder, IR_MUL, lhs, rhs);
                        break;
                    case TOKEN_SLASH_ASSIGN:
                        final_value = build_binop(builder, IR_DIV, lhs, rhs);
                        break;
                    case TOKEN_MODULO_ASSIGN:
                        final_value = build_binop(builder, IR_MOD, lhs, rhs);
                        break;
                    default:
                        ir_builder_set_error(builder, "Unsupported compound assignment operator");
                        return nullptr;
                }
            }

            build_store(builder, final_value, local_ptr);
            return final_value;
        }

        if (!sym) {
            ir_builder_set_error(builder, "Undefined variable: %s", name_buf);
            return nullptr;
        }

        IRValue* var_ptr = ir_builder_get_symbol_value(builder, sym);
        if (!var_ptr) {
            ir_builder_set_error(builder, "Variable not in IR: %s", name_buf);
            return nullptr;
        }

        // Handle compound assignments (+=, -=, *=, /=, %=)
        IRValue* final_value = rhs;
        if (assign_op != TOKEN_ASSIGN) {
            // Load current value
            IRValue* lhs = build_load(builder, var_ptr);

            // Apply the operation
            switch (assign_op) {
                case TOKEN_PLUS_ASSIGN:
                    final_value = build_binop(builder, IR_ADD, lhs, rhs);
                    break;
                case TOKEN_MINUS_ASSIGN:
                    final_value = build_binop(builder, IR_SUB, lhs, rhs);
                    break;
                case TOKEN_STAR_ASSIGN:
                    final_value = build_binop(builder, IR_MUL, lhs, rhs);
                    break;
                case TOKEN_SLASH_ASSIGN:
                    final_value = build_binop(builder, IR_DIV, lhs, rhs);
                    break;
                case TOKEN_MODULO_ASSIGN:
                    final_value = build_binop(builder, IR_MOD, lhs, rhs);
                    break;
                default:
                    ir_builder_set_error(builder, "Unsupported compound assignment operator");
                    return nullptr;
            }
        }

        build_store(builder, final_value, var_ptr);
        return final_value;
    }

    // Handle array/member assignment
    if (assign->target->type == EXPR_INDEX) {
        // Array element assignment: arr[idx] = value
        ASTIndexExpr const* index = &assign->target->as.index;

        IRValue* array = ir_builder_translate_expr(builder, index->array, symbols);
        if (!array) {
            return nullptr;
        }

        IRValue* idx = ir_builder_translate_expr(builder, index->index, symbols);
        if (!idx) {
            return nullptr;
        }

        // Dynamic JSON values use tagged handles. Select the setter from the
        // source index kind instead of lowering every `any[...] = value` to
        // IR_ARRAY_SET, which is only valid for statically typed arrays.
        auto const array_type_view = vj::IRValueView{array}.type();
        if (array_type_view && array_type_view.kind() == vj::IRTypeKindEnum::Any) {
            const char* getter_name = nullptr;
            const char* setter_name = nullptr;
            Type const* semantic_index_type =
                type_resolve(ir_builder_get_semantic_expr_type(builder, index->index, symbols));
            if ((semantic_index_type &&
                 vj::TypeView(semantic_index_type).kind() == vj::TypeKindEnum::String) ||
                (index->index && index->index->type == EXPR_STRING)) {
                getter_name = "_json_object_get_value";
                setter_name = "_json_object_set_value";
            } else if ((semantic_index_type &&
                        vj::TypeView(semantic_index_type).kind() == vj::TypeKindEnum::Int) ||
                       (index->index && index->index->type == EXPR_INTEGER)) {
                getter_name = "_json_array_get_value";
                setter_name = "_json_array_set_value";
            }
            if (!getter_name || !setter_name) {
                ir_builder_set_error(builder,
                                     "Dynamic index assignment requires a string or integer key");
                return nullptr;
            }

            const Symbol* setter = symbol_table_lookup(symbols, setter_name);
            if (!setter || setter->kind != SYMBOL_FUNCTION) {
                ir_builder_set_error(builder, "JSON dynamic index setter contract is unavailable");
                return nullptr;
            }
            IRValue* setter_fn = ir_builder_make_function_ref_from_symbol(
                builder, symbols, setter, nullptr, setter_name);
            if (!setter_fn) {
                ir_builder_set_error(builder, "Unable to resolve JSON dynamic index setter");
                return nullptr;
            }

            IRValue* final_value = rhs;
            if (assign_op != TOKEN_ASSIGN) {
                const Symbol* getter = symbol_table_lookup(symbols, getter_name);
                if (!getter || getter->kind != SYMBOL_FUNCTION) {
                    ir_builder_set_error(builder,
                                         "JSON dynamic index getter contract is unavailable");
                    return nullptr;
                }
                IRValue* getter_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, getter, nullptr, getter_name);
                if (!getter_fn) {
                    ir_builder_set_error(builder, "Unable to resolve JSON dynamic index getter");
                    return nullptr;
                }
                IRValue* get_args[2] = {array, idx};
                IRValue* current = build_call(builder, getter_fn, get_args, 2, false);
                if (!current) {
                    ir_builder_set_error(builder, "Unable to read JSON dynamic index");
                    return nullptr;
                }

                switch (assign_op) {
                    case TOKEN_PLUS_ASSIGN:
                        final_value = build_binop(builder, IR_ADD, current, rhs);
                        break;
                    case TOKEN_MINUS_ASSIGN:
                        final_value = build_binop(builder, IR_SUB, current, rhs);
                        break;
                    case TOKEN_STAR_ASSIGN:
                        final_value = build_binop(builder, IR_MUL, current, rhs);
                        break;
                    case TOKEN_SLASH_ASSIGN:
                        final_value = build_binop(builder, IR_DIV, current, rhs);
                        break;
                    case TOKEN_MODULO_ASSIGN:
                        final_value = build_binop(builder, IR_MOD, current, rhs);
                        break;
                    default:
                        ir_builder_set_error(builder,
                                             "Unsupported dynamic index compound assignment operator");
                        return nullptr;
                }
                if (!final_value) {
                    return nullptr;
                }
            }

            IRValue* set_args[3] = {array, idx, final_value};
            build_call(builder, setter_fn, set_args, 3, true);
            if (index->array->type == EXPR_MEMBER || index->array->type == EXPR_INDEX) {
                if (!ir_writeback_nested_lvalue(builder, index->array, array, symbols)) {
                    return nullptr;
                }
            }
            return final_value;
        }

        // Handle compound assignments for array elements
        IRValue* final_value = rhs;
        if (assign_op != TOKEN_ASSIGN) {
            // Load current value first
            IRInstruction* get_inst = ir_inst_create(IR_ARRAY_GET, rhs->type);
            IRValue* current = ir_builder_create_temp(builder, rhs->type);
            get_inst->result = current;
            current->reg.def = get_inst;
            ir_inst_add_operand(get_inst, array);
            ir_inst_add_operand(get_inst, idx);
            ir_block_append_inst(builder->current_block, get_inst);

            // Apply operation
            switch (assign_op) {
                case TOKEN_PLUS_ASSIGN:
                    final_value = build_binop(builder, IR_ADD, current, rhs);
                    break;
                case TOKEN_MINUS_ASSIGN:
                    final_value = build_binop(builder, IR_SUB, current, rhs);
                    break;
                case TOKEN_STAR_ASSIGN:
                    final_value = build_binop(builder, IR_MUL, current, rhs);
                    break;
                case TOKEN_SLASH_ASSIGN:
                    final_value = build_binop(builder, IR_DIV, current, rhs);
                    break;
                case TOKEN_MODULO_ASSIGN:
                    final_value = build_binop(builder, IR_MOD, current, rhs);
                    break;
                default:
                    ir_builder_set_error(builder,
                                         "Unsupported array compound assignment operator");
                    return nullptr;
            }
        }

        // Create IR_ARRAY_SET instruction
        IRInstruction* inst = ir_inst_create(IR_ARRAY_SET, nullptr);
        ir_inst_add_operand(inst, array);
        ir_inst_add_operand(inst, idx);
        ir_inst_add_operand(inst, final_value);
        ir_block_append_inst(builder->current_block, inst);

        return final_value;
    }

    if (assign->target->type == EXPR_MEMBER) {
        // Member assignment: obj.field = value
        ASTMemberExpr const* member = &assign->target->as.member;

        IRValue* object = ir_builder_translate_expr(builder, member->object, symbols);
        if (!object) {
            return nullptr;
        }

        // Dynamic objects are represented as tagged JSON values, not structs.
        // Never lower their member writes to field index zero: resolve the
        // runtime setter contract just like member reads do.
        auto const object_type_view = vj::IRValueView{object}.type();
        if (object_type_view && object_type_view.kind() == vj::IRTypeKindEnum::Any) {
            const Symbol* setter = symbol_table_lookup(symbols, "_json_object_set_value");
            if (!setter || setter->kind != SYMBOL_FUNCTION) {
                ir_builder_set_error(builder, "JSON object member runtime contract is unavailable");
                return nullptr;
            }
            IRValue* setter_fn = ir_builder_make_function_ref_from_symbol(
                builder, symbols, setter, nullptr, "_json_object_set_value");
            if (!setter_fn) {
                ir_builder_set_error(builder, "Unable to resolve JSON object member setter");
                return nullptr;
            }

            IRValue* final_value = rhs;
            if (assign_op != TOKEN_ASSIGN) {
                const Symbol* getter = symbol_table_lookup(symbols, "_json_object_get_value");
                if (!getter || getter->kind != SYMBOL_FUNCTION) {
                    ir_builder_set_error(builder, "JSON object member getter contract is unavailable");
                    return nullptr;
                }
                IRValue* getter_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, getter, nullptr, "_json_object_get_value");
                if (!getter_fn) {
                    ir_builder_set_error(builder, "Unable to resolve JSON object member getter");
                    return nullptr;
                }
                IRValue* key = ir_builder_get_or_create_string(
                    builder, member->member, member->member_length);
                IRValue* get_args[2] = {object, key};
                IRValue* current = build_call(builder, getter_fn, get_args, 2, false);
                if (!current) {
                    ir_builder_set_error(builder, "Unable to read JSON object member");
                    return nullptr;
                }

                switch (assign_op) {
                    case TOKEN_PLUS_ASSIGN:
                        final_value = build_binop(builder, IR_ADD, current, rhs);
                        break;
                    case TOKEN_MINUS_ASSIGN:
                        final_value = build_binop(builder, IR_SUB, current, rhs);
                        break;
                    case TOKEN_STAR_ASSIGN:
                        final_value = build_binop(builder, IR_MUL, current, rhs);
                        break;
                    case TOKEN_SLASH_ASSIGN:
                        final_value = build_binop(builder, IR_DIV, current, rhs);
                        break;
                    case TOKEN_MODULO_ASSIGN:
                        final_value = build_binop(builder, IR_MOD, current, rhs);
                        break;
                    default:
                        ir_builder_set_error(builder,
                                             "Unsupported dynamic object compound assignment operator");
                        return nullptr;
                }
                if (!final_value) {
                    return nullptr;
                }
            }

            IRValue* key = ir_builder_get_or_create_string(
                builder, member->member, member->member_length);
            IRValue* set_args[3] = {object, key, final_value};
            build_call(builder, setter_fn, set_args, 3, true);

            if (member->object->type == EXPR_MEMBER || member->object->type == EXPR_INDEX) {
                if (!ir_writeback_nested_lvalue(builder, member->object, object, symbols)) {
                    return nullptr;
                }
            }
            return final_value;
        }

        // Find field index
        size_t field_index = 0;
        if (object_type_view.is_struct()) {
            auto const field_names = object_type_view.struct_field_names();
            for (size_t i = 0; i < field_names.size(); i++) {
                if (field_names[i]) {
                    if (strlen(field_names[i]) == member->member_length &&
                        strncmp(field_names[i], member->member,
                                member->member_length) == 0) {
                        field_index = i;
                        break;
                    }
                }
            }
        }

        // Handle compound assignments for struct fields
        IRValue* final_value = rhs;
        if (assign_op != TOKEN_ASSIGN) {
            // Load current value first
            IRType* field_type = rhs->type;
            IRInstruction* get_inst = ir_inst_create(IR_STRUCT_GET, field_type);
            IRValue* current = ir_builder_create_temp(builder, field_type);
            get_inst->result = current;
            current->reg.def = get_inst;
            ir_inst_add_operand(get_inst, object);
            IRValue* idx_val = ir_value_create_const_int((int64_t)field_index, IR_TYPE_I64);
            ir_inst_add_operand(get_inst, idx_val);
            ir_block_append_inst(builder->current_block, get_inst);

            // Apply operation
            switch (assign_op) {
                case TOKEN_PLUS_ASSIGN:
                    final_value = build_binop(builder, IR_ADD, current, rhs);
                    break;
                case TOKEN_MINUS_ASSIGN:
                    final_value = build_binop(builder, IR_SUB, current, rhs);
                    break;
                case TOKEN_STAR_ASSIGN:
                    final_value = build_binop(builder, IR_MUL, current, rhs);
                    break;
                case TOKEN_SLASH_ASSIGN:
                    final_value = build_binop(builder, IR_DIV, current, rhs);
                    break;
                case TOKEN_MODULO_ASSIGN:
                    final_value = build_binop(builder, IR_MOD, current, rhs);
                    break;
                default:
                    ir_builder_set_error(builder,
                                         "Unsupported member compound assignment operator");
                    return nullptr;
            }
        }

        // Create IR_STRUCT_SET instruction
        IRInstruction* inst = ir_inst_create(IR_STRUCT_SET, nullptr);
        ir_inst_add_operand(inst, object);
        IRValue* idx_val = ir_value_create_const_int((int64_t)field_index, IR_TYPE_I64);
        ir_inst_add_operand(inst, idx_val);
        ir_inst_add_operand(inst, final_value);
        ir_block_append_inst(builder->current_block, inst);

        return final_value;
    }

    ir_builder_set_error(builder, "Unsupported assignment target");
    return nullptr;
}

static bool translate_destruct_assignment_pattern(IRBuilder* builder,
                                                  const ASTPattern* pattern,
                                                  IRValue* value, SymbolTable* symbols) {
    return translate_binding_pattern(builder, pattern, value, symbols, IR_PATTERN_ASSIGN, false);
}

static IRValue* translate_destruct_assignment_expr(IRBuilder* builder, ASTExpr* expr,
                                                   SymbolTable* symbols) {
    if (!builder || !expr || expr->type != EXPR_DESTRUCT_ASSIGN) {
        return nullptr;
    }
    IRValue* value = ir_builder_translate_expr(builder, expr->as.destruct_assign.value, symbols);
    if (!value) {
        return nullptr;
    }
    if (!translate_destruct_assignment_pattern(builder, expr->as.destruct_assign.pattern, value,
                                               symbols)) {
        return nullptr;
    }
    return value;
}

static IRValue* translate_ternary_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTTernaryExpr const* ternary = &expr->as.ternary;

    // Create blocks for then, else, and merge
    IRBasicBlock* then_block = ir_builder_create_block(builder, "ternary.then");
    IRBasicBlock* else_block = ir_builder_create_block(builder, "ternary.else");
    IRBasicBlock* merge_block = ir_builder_create_block(builder, "ternary.merge");

    // Get result type from then expression
    IRType* result_type = ir_builder_get_expr_type(builder, ternary->then_expr, symbols);
    if (!result_type) {
        result_type = ir_type_create_primitive(IR_TYPE_I64);
    }

    // Allocate a temporary variable to store the result
    IRValue* result_ptr = build_alloca(builder, result_type, "ternary.result");

    // Evaluate condition
    IRValue* cond = ir_builder_translate_expr(builder, ternary->condition, symbols);
    if (!cond) {
        return nullptr;
    }

    // Branch based on condition
    build_branch(builder, cond, then_block, else_block);

    // Then branch: evaluate then_expr and store to result
    ir_builder_set_insert_point(builder, then_block);
    IRValue* then_val = ir_builder_translate_expr(builder, ternary->then_expr, symbols);
    if (!then_val) {
        return nullptr;
    }
    build_store(builder, then_val, result_ptr);
    build_jump(builder, merge_block);

    // Else branch: evaluate else_expr and store to result
    ir_builder_set_insert_point(builder, else_block);
    IRValue* else_val = ir_builder_translate_expr(builder, ternary->else_expr, symbols);
    if (!else_val) {
        return nullptr;
    }
    build_store(builder, else_val, result_ptr);
    build_jump(builder, merge_block);

    // Merge block: load the result
    ir_builder_set_insert_point(builder, merge_block);
    return build_load(builder, result_ptr);
}

static const Symbol* ir_builder_lookup_pattern_variant(SymbolTable* symbols,
                                                 const ASTPattern* pattern) {
    if (!symbols || !pattern || pattern->kind != PATTERN_VARIANT ||
        !pattern->as.variant.name || pattern->as.variant.name_length == 0) {
        return nullptr;
    }
    char name[512];
    if (pattern->as.variant.name_length >= sizeof(name)) {
        return nullptr;
    }
    memcpy(name, pattern->as.variant.name, pattern->as.variant.name_length);
    name[pattern->as.variant.name_length] = '\0';
    const Symbol* symbol = symbol_table_lookup(symbols, name);
    return symbol && symbol->kind == SYMBOL_ENUM_MEMBER ? symbol : nullptr;
}

/**
 * Helper function to bind pattern variables to their values
 * Called when a pattern matches, before executing the arm body
 */
static void bind_pattern_variables(IRBuilder* builder, ASTPattern* pattern, IRValue* value,
                                   SymbolTable* symbols) {
    (void)translate_binding_pattern(builder, pattern, value, symbols, IR_PATTERN_MATCH, false);
}

static void bind_match_pattern_variables(IRBuilder* builder, ASTPattern* pattern, IRValue* subject,
                                         SymbolTable* symbols,
                                         const Type* semantic_subject_type) {
    if (pattern && pattern->kind == PATTERN_VARIANT && pattern->as.variant.is_type_pattern) {
        Type const* resolved_subject = semantic_subject_type
                                           ? type_resolve(const_cast<Type*>(semantic_subject_type))
                                           : nullptr;
        const auto subject_variants =
            resolved_subject && vj::TypeView(resolved_subject).kind() == vj::TypeKindEnum::Union
                ? vj::TypeView(resolved_subject).union_variants()
                : std::span<const Type* const>{};
        if (!subject_variants.empty() &&
            pattern->as.variant.name && pattern->as.variant.name_length > 0 &&
            pattern->as.variant.inner &&
            pattern->as.variant.inner->kind == PATTERN_IDENTIFIER) {
            for (Type const* variant_candidate : subject_variants) {
                Type* variant = type_resolve(const_cast<Type*>(variant_candidate));
                if (!variant || vj::TypeView(variant).kind() != vj::TypeKindEnum::Interface) {
                    continue;
                }
                const auto variant_name = vj::TypeView(variant).name();
                if (variant_name.size() != pattern->as.variant.name_length ||
                    strncmp(variant_name.data(), pattern->as.variant.name,
                            pattern->as.variant.name_length) != 0) {
                    continue;
                }
                char binding_name[256];
                size_t const binding_length = pattern->as.variant.inner->as.identifier.name_length;
                if (binding_length >= sizeof(binding_name)) break;
                memcpy(binding_name, pattern->as.variant.inner->as.identifier.name,
                       binding_length);
                binding_name[binding_length] = '\0';
                Symbol* binding = symbol_table_lookup_local(symbols, binding_name);
                if (binding) symbol_set_type(binding, variant);
                break;
            }
        }
        if (pattern->as.variant.inner) {
            if (pattern->as.variant.inner->kind == PATTERN_VARIANT) {
                bind_match_pattern_variables(builder, pattern->as.variant.inner, subject, symbols,
                                             semantic_subject_type);
            } else {
                (void)translate_binding_pattern(builder, pattern->as.variant.inner, subject,
                                                symbols, IR_PATTERN_MATCH, false);
            }
        }
        return;
    }
    if (!pattern || pattern->kind != PATTERN_VARIANT || !pattern->as.variant.inner) {
        bind_pattern_variables(builder, pattern, subject, symbols);
        return;
    }

    Symbol const* variant_symbol = ir_builder_lookup_pattern_variant(symbols, pattern);
    if (!variant_symbol || !variant_symbol->enum_variant) {
        bind_pattern_variables(builder, pattern, subject, symbols);
        return;
    }

    IRType* payload_type = ir_builder_enum_payload_type(
        builder, variant_symbol->enum_variant, variant_symbol->enum_decl,
        semantic_subject_type);
    if (!payload_type) {
        if (!builder->has_error)
            ir_builder_set_error(builder, "Cannot resolve checked match payload type");
        return;
    }
    IRInstruction* payload_inst = ir_inst_create(IR_VARIANT_GET_PAYLOAD, payload_type);
    IRValue* payload = ir_builder_create_temp(builder, payload_type);
    payload_inst->result = payload;
    payload->reg.def = payload_inst;
    ir_inst_add_operand(payload_inst, subject);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    ir_inst_add_operand(payload_inst, ir_value_create_const_int(
        static_cast<int64_t>(variant_symbol->enum_discriminant), IR_TYPE_I64));
#endif
    ir_block_append_inst(builder->current_block, payload_inst);
    Type const* semantic_payload_type = nullptr;
    if (!variant_symbol->enum_variant->is_struct_variant &&
        variant_symbol->enum_variant->tuple_type_count == 1) {
        semantic_payload_type = ir_builder_enum_payload_semantic_type(
            builder, variant_symbol->enum_decl,
            variant_symbol->enum_variant->tuple_types[0], semantic_subject_type);
    }
    if (pattern->as.variant.inner->kind == PATTERN_VARIANT) {
        bind_match_pattern_variables(builder, pattern->as.variant.inner, payload, symbols,
                                     semantic_payload_type);
    } else {
        (void)translate_binding_pattern(builder, pattern->as.variant.inner, payload, symbols,
                                        IR_PATTERN_MATCH, false);
    }
}

/**
 * Recursively generate IR for pattern comparison.
 * Tests if 'subject' matches 'pattern', jumping to success_block on match
 * or fail_block on mismatch. Handles nested destructuring automatically.
 */
static void generate_pattern_comparison(IRBuilder* builder, ASTPattern* pattern, IRValue* subject,
                                        SymbolTable* symbols, IRBasicBlock* success_block,
                                        IRBasicBlock* fail_block,
                                        const Type* semantic_subject_type) {
    if (!pattern) {
        build_jump(builder, success_block);
        return;
    }

    switch (pattern->kind) {
        case PATTERN_WILDCARD:
        case PATTERN_IDENTIFIER:
            // Always match
            build_jump(builder, success_block);
            break;

        case PATTERN_LITERAL: {
            IRValue* pattern_val =
                ir_builder_translate_expr(builder, pattern->as.literal.value, symbols);
            if (pattern_val) {
                if (pattern->as.literal.value &&
                    pattern->as.literal.value->type == EXPR_NULL && subject && subject->type) {
                    IRInstruction* is_inst =
                        ir_inst_create(IR_TYPE_IS, ir_type_create_primitive(IR_TYPE_I1));
                    IRValue* is_null =
                        ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                    is_inst->result = is_null;
                    is_null->reg.def = is_inst;
                    ir_inst_add_operand(is_inst, subject);
                    ir_inst_add_operand(
                        is_inst, ir_value_create_const_int(VJ_THROWN_VALUE_NULL, IR_TYPE_I64));
                    ir_block_append_inst(builder->current_block, is_inst);
                    build_branch(builder, is_null, success_block, fail_block);
                } else {
                    IRValue* cmp = build_cmp(builder, IR_CMP_EQ, subject, pattern_val);
                    build_branch(builder, cmp, success_block, fail_block);
                }
            } else {
                build_jump(builder, fail_block);
            }
            break;
        }

        case PATTERN_VARIANT: {
            if (pattern->as.variant.is_type_pattern) {
                IRType const* named_type = ir_builder_resolve_type_name(
                    builder, pattern->as.variant.name, pattern->as.variant.name_length);
                // Generic struct patterns omit type arguments in the surface
                // syntax. When the subject is the matching applied struct,
                // use its concrete IR identity so the runtime hash matches
                // the instantiated constructor type.
                Type* resolved_subject = semantic_subject_type
                                             ? type_resolve(const_cast<Type*>(semantic_subject_type))
                                             : nullptr;
                Type const* named_semantic_type = ir_builder_resolve_semantic_type_name(
                    builder, symbols, pattern->as.variant.name, pattern->as.variant.name_length);
                Type* concrete_struct_subject = resolved_subject;
                auto const named_type_view = vj::IRTypeView{named_type};
                const auto subject_variants =
                    resolved_subject &&
                            vj::TypeView(resolved_subject).kind() == vj::TypeKindEnum::Union
                        ? vj::TypeView(resolved_subject).union_variants()
                        : std::span<const Type* const>{};
                if (!subject_variants.empty() && named_type_view.is_struct()) {
                    for (Type const* variant_candidate : subject_variants) {
                        Type* variant = type_resolve(const_cast<Type*>(variant_candidate));
                        if (!variant ||
                            vj::TypeView(variant).kind() != vj::TypeKindEnum::Struct) {
                            continue;
                        }
                        const auto variant_name = vj::TypeView(variant).name();
                        if (variant_name.size() == pattern->as.variant.name_length &&
                            strncmp(variant_name.data(), pattern->as.variant.name,
                                    pattern->as.variant.name_length) == 0) {
                            concrete_struct_subject = variant;
                            break;
                        }
                    }
                }
                std::string_view const named_type_name = named_type_view.name();
                const bool concrete_is_struct =
                    concrete_struct_subject &&
                    vj::TypeView(concrete_struct_subject).kind() == vj::TypeKindEnum::Struct;
                std::string_view concrete_name;
                std::span<const Type* const> concrete_applied_arguments;
                if (concrete_is_struct) {
                    const auto concrete_struct_view = vj::TypeView(concrete_struct_subject);
                    concrete_name = concrete_struct_view.name();
                    concrete_applied_arguments = concrete_struct_view.struct_applied_arguments();
                }
                if (named_type_view.is_struct() && !concrete_applied_arguments.empty() &&
                    !concrete_name.empty() && !named_type_name.empty()) {
                    size_t const subject_name_length = concrete_name.size();
                    size_t const pattern_name_length = named_type->name_length;
                    bool const same_base =
                        subject_name_length >= pattern_name_length &&
                        strncmp(concrete_name.data(), named_type_name.data(),
                                pattern_name_length) == 0 &&
                        (subject_name_length == pattern_name_length ||
                         concrete_name[pattern_name_length] == '<');
                    if (same_base) {
                        named_type = ir_builder_ast_type_to_ir(builder, concrete_struct_subject);
                    }
                }
                uint32_t type_id = 0;
                if (named_semantic_type &&
                    vj::TypeView(named_semantic_type).kind() == vj::TypeKindEnum::Interface) {
                    // Interface values use a disjoint runtime identity space so
                    // interface ids cannot collide with primitive/struct ids.
                    type_id = 0x20000000U | type_interface_id(named_semantic_type);
                } else if (named_type) {
                    switch (named_type->kind) {
                        case IR_TYPE_STRING: type_id = VJ_THROWN_VALUE_STRING; break;
                        case IR_TYPE_I64: type_id = VJ_THROWN_VALUE_INT; break;
                        case IR_TYPE_F64: type_id = VJ_THROWN_VALUE_FLOAT; break;
                        case IR_TYPE_I1: type_id = VJ_THROWN_VALUE_BOOL; break;
                        case IR_TYPE_ARRAY: type_id = VJ_THROWN_VALUE_ARRAY; break;
                        case IR_TYPE_STRUCT:
                            if (named_type->name && named_type->name_length > 0) {
                                type_id = vj_user_exception_type_id(named_type->name,
                                                                     named_type->name_length);
                            }
                            break;
                        case IR_TYPE_FUNCTION: type_id = VJ_THROWN_VALUE_FUNCTION; break;
                        default: break;
                    }
                }
                if (type_id == 0) {
                    build_jump(builder, fail_block);
                    break;
                }
                IRInstruction* is_inst =
                    ir_inst_create(IR_TYPE_IS, ir_type_create_primitive(IR_TYPE_I1));
                IRValue* is_type =
                    ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                is_inst->result = is_type;
                is_type->reg.def = is_inst;
                ir_inst_add_operand(is_inst, subject);
                ir_inst_add_operand(is_inst,
                                    ir_value_create_const_int((int64_t)type_id, IR_TYPE_I64));
                ir_block_append_inst(builder->current_block, is_inst);
                if (!pattern->as.variant.inner) {
                    build_branch(builder, is_type, success_block, fail_block);
                    break;
                }
                IRBasicBlock* payload_block =
                    ir_builder_create_block(builder, "match.type_pattern_payload");
                build_branch(builder, is_type, payload_block, fail_block);
                ir_builder_set_insert_point(builder, payload_block);
                generate_pattern_comparison(builder, pattern->as.variant.inner, subject, symbols,
                                            success_block, fail_block, semantic_subject_type);
                break;
            }
            Symbol const* variant_sym = ir_builder_lookup_pattern_variant(symbols, pattern);
            int64_t const discriminant = variant_sym ? (int64_t)variant_sym->enum_discriminant : 0;
            IRValue* tag = ir_value_create_const_int(discriminant, IR_TYPE_I64);
            bool const has_payload = (variant_sym != nullptr) &&
                                     (variant_sym->enum_variant != nullptr) &&
                                     variant_sym->enum_variant->has_data;
            if (!has_payload) {
                // Unit variants still use the tagged object representation.
                // Comparing the object itself with the numeric discriminant
                // only works for legacy scalar encodings and makes canonical
                // Option::None/other unit variants fail across every module
                // boundary.
                IRInstruction* is_inst =
                    ir_inst_create(IR_VARIANT_IS, ir_type_create_primitive(IR_TYPE_I1));
                IRValue* is_variant =
                    ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
                is_inst->result = is_variant;
                is_variant->reg.def = is_inst;
                ir_inst_add_operand(is_inst, subject);
                ir_inst_add_operand(is_inst, tag);
                ir_block_append_inst(builder->current_block, is_inst);
                build_branch(builder, is_variant, success_block, fail_block);
                break;
            }

            IRInstruction* is_inst =
                ir_inst_create(IR_VARIANT_IS, ir_type_create_primitive(IR_TYPE_I1));
            IRValue* is_variant =
                ir_builder_create_temp(builder, ir_type_create_primitive(IR_TYPE_I1));
            is_inst->result = is_variant;
            is_variant->reg.def = is_inst;
            ir_inst_add_operand(is_inst, subject);
            ir_inst_add_operand(is_inst, tag);
            ir_block_append_inst(builder->current_block, is_inst);

            if (!pattern->as.variant.inner) {
                build_branch(builder, is_variant, success_block, fail_block);
                break;
            }

            IRBasicBlock* payload_block =
                ir_builder_create_block(builder, "match.variant_payload");
            build_branch(builder, is_variant, payload_block, fail_block);
            ir_builder_set_insert_point(builder, payload_block);

            IRType* payload_type =
                ir_builder_enum_payload_type(builder, variant_sym->enum_variant,
                                             variant_sym->enum_decl, semantic_subject_type);
            IRInstruction* payload_inst = ir_inst_create(IR_VARIANT_GET_PAYLOAD, payload_type);
            IRValue* payload = ir_builder_create_temp(builder, payload_type);
            payload_inst->result = payload;
            payload->reg.def = payload_inst;
            ir_inst_add_operand(payload_inst, subject);
#ifdef VJ_CPP_PRODUCT_EXECUTION
            ir_inst_add_operand(payload_inst, tag);
#endif
            ir_block_append_inst(builder->current_block, payload_inst);
            Type const* semantic_payload_type = nullptr;
            if (variant_sym->enum_variant && !variant_sym->enum_variant->is_struct_variant &&
                variant_sym->enum_variant->tuple_type_count == 1) {
                semantic_payload_type = ir_builder_enum_payload_semantic_type(
                    builder, variant_sym->enum_decl,
                    variant_sym->enum_variant->tuple_types[0], semantic_subject_type);
            }
            generate_pattern_comparison(builder, pattern->as.variant.inner, payload, symbols,
                                        success_block, fail_block, semantic_payload_type);
            break;
        }

        case PATTERN_RANGE: {
            IRValue* start_val =
                ir_builder_translate_expr(builder, pattern->as.range.start, symbols);
            IRValue* end_val = ir_builder_translate_expr(builder, pattern->as.range.end, symbols);
            if (start_val && end_val) {
                IRValue* ge_start = build_cmp(builder, IR_CMP_GE, subject, start_val);
                IRBasicBlock* range_end_check = ir_builder_create_block(builder, "match.range_end");
                build_branch(builder, ge_start, range_end_check, fail_block);

                ir_builder_set_insert_point(builder, range_end_check);
                IROpcode const end_cmp = pattern->as.range.inclusive ? IR_CMP_LE : IR_CMP_LT;
                IRValue* cmp_end = build_cmp(builder, end_cmp, subject, end_val);
                build_branch(builder, cmp_end, success_block, fail_block);
            } else {
                build_jump(builder, fail_block);
            }
            break;
        }

        case PATTERN_OR: {
            for (size_t j = 0; j < pattern->as.or_pattern.pattern_count; j++) {
                bool const is_last = (j + 1 >= pattern->as.or_pattern.pattern_count);
                IRBasicBlock* or_next =
                    is_last ? fail_block : ir_builder_create_block(builder, "match.or_next");
                IRBasicBlock* or_matched =
                    ir_builder_create_block(builder, "match.or_matched");
                generate_pattern_comparison(builder, pattern->as.or_pattern.patterns[j], subject,
                                            symbols, or_matched, or_next,
                                            semantic_subject_type);
                ir_builder_set_insert_point(builder, or_matched);
                bind_pattern_variables(builder, pattern->as.or_pattern.patterns[j], subject,
                                       symbols);
                build_jump(builder, success_block);
                if (!is_last) {
                    ir_builder_set_insert_point(builder, or_next);
                }
            }
            break;
        }

        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if(subject->type && subject->type->kind==IR_TYPE_STRUCT) {
                const size_t count=pattern->as.array.element_count;
                if(pattern->as.array.rest || count!=subject->type->struct_type.field_count) {
                    ir_builder_set_error(builder,"Checked enum tuple pattern requires its exact arity");
                    build_jump(builder,fail_block); break;
                }
                if(count==0) { build_jump(builder,success_block); break; }
                for(size_t i=0;i<count;++i) {
                    auto* field_type=subject->type->struct_type.field_types[i];
                    auto* get=ir_inst_create(IR_STRUCT_GET,field_type);
                    if(!get) { ir_builder_set_error(builder,"Cannot allocate checked tuple extraction"); break; }
                    ir_block_append_inst(builder->current_block,get);
                    auto* field=ir_builder_create_temp(builder,field_type); if(!field) break;
                    get->result=field; field->reg.def=get;
                    ir_inst_add_operand(get,subject); ir_inst_add_operand(get,ir_value_create_const_int(i,IR_TYPE_I64));
                    auto* next=i+1<count ? ir_builder_create_block(builder,"match.tuple.field") : success_block;
                    if(!next) break;
                    generate_pattern_comparison(builder,pattern->as.array.elements[i],field,symbols,next,fail_block,nullptr);
                    if(i+1<count) ir_builder_set_insert_point(builder,next);
                }
                break;
            }
#endif
            size_t const elem_count = pattern->as.array.element_count;
            IRType* int_type = ir_type_create_primitive(IR_TYPE_I64);
            auto const subject_type_view = vj::IRValueView{subject}.type();
            auto const element_type_view = subject_type_view.array_element_type();
            bool const dynamic_array =
                subject_type_view &&
                (subject_type_view.kind() == vj::IRTypeKindEnum::Any ||
                 (subject_type_view.is_array() && element_type_view &&
                  element_type_view.kind() == vj::IRTypeKindEnum::Any));
            IRValue* get_fn = nullptr;
            IRValue* length_fn = nullptr;
            if (dynamic_array) {
                const Symbol* get_sym = symbol_table_lookup(symbols, "_json_array_get_value");
                const Symbol* length_sym = symbol_table_lookup(symbols, "_json_array_length_value");
                if (!get_sym || get_sym->kind != SYMBOL_FUNCTION || !length_sym ||
                    length_sym->kind != SYMBOL_FUNCTION) {
                    build_jump(builder, fail_block);
                    break;
                }
                get_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, get_sym, nullptr, "_json_array_get_value");
                length_fn = ir_builder_make_function_ref_from_symbol(
                    builder, symbols, length_sym, nullptr, "_json_array_length_value");
                if (!get_fn || !length_fn) {
                    build_jump(builder, fail_block);
                    break;
                }
            }
            IRValue* actual_length = nullptr;
            if (dynamic_array) {
                IRValue* length_args[1] = {subject};
                actual_length = build_call(builder, length_fn, length_args, 1, false);
            } else {
                IRInstruction* len_inst = ir_inst_create(IR_ARRAY_LEN, int_type);
                actual_length = ir_builder_create_temp(builder, int_type);
                len_inst->result = actual_length;
                actual_length->reg.def = len_inst;
                ir_inst_add_operand(len_inst, subject);
                ir_block_append_inst(builder->current_block, len_inst);
            }
            if (!actual_length) {
                build_jump(builder, fail_block);
                break;
            }

            IRValue* required_length =
                ir_value_create_const_int((int64_t)elem_count, IR_TYPE_I64);
            IROpcode const length_op = pattern->as.array.rest ? IR_CMP_GE : IR_CMP_EQ;
            IRValue* length_matches =
                build_cmp(builder, length_op, actual_length, required_length);

            if (elem_count == 0) {
                build_branch(builder, length_matches, success_block, fail_block);
                break;
            }

            IRBasicBlock* elements_start =
                ir_builder_create_block(builder, "match.arr_length_ok");
            build_branch(builder, length_matches, elements_start, fail_block);
            ir_builder_set_insert_point(builder, elements_start);

            // Create blocks for each element check (except first, uses current insert point)
            IRBasicBlock** elem_blocks =
                static_cast<IRBasicBlock**>(vj_heap_calloc(elem_count, sizeof(IRBasicBlock*)));
            for (size_t j = 1; j < elem_count; j++) {
                elem_blocks[j] = ir_builder_create_block(builder, "match.arr_elem");
            }

            for (size_t j = 0; j < elem_count; j++) {
                ASTPattern* elem_pattern = pattern->as.array.elements[j];
                IRBasicBlock* next_success =
                    (j + 1 < elem_count) ? elem_blocks[j + 1] : success_block;

                if (j > 0) {
                    ir_builder_set_insert_point(builder, elem_blocks[j]);
                }

                // Extract element from subject array
                IRValue* idx = ir_value_create_const_int((int64_t)j, IR_TYPE_I64);
                IRType* elem_type = ir_type_create_primitive(IR_TYPE_I64);
                if (subject_type_view.is_array()) {
                    elem_type = const_cast<IRType*>(element_type_view.raw());
                }
                IRValue* elem_val = nullptr;
                if (dynamic_array) {
                    IRValue* get_args[2] = {subject, idx};
                    elem_val = build_call(builder, get_fn, get_args, 2, false);
                } else {
                    IRInstruction* get_inst = ir_inst_create(IR_ARRAY_GET, elem_type);
                    elem_val = ir_builder_create_temp(builder, elem_type);
                    get_inst->result = elem_val;
                    elem_val->reg.def = get_inst;
                    ir_inst_add_operand(get_inst, subject);
                    ir_inst_add_operand(get_inst, idx);
                    ir_block_append_inst(builder->current_block, get_inst);
                }
                if (!elem_val) {
                    build_jump(builder, fail_block);
                    break;
                }

                // Recursively compare sub-pattern against extracted element
                generate_pattern_comparison(builder, elem_pattern, elem_val, symbols, next_success,
                                            fail_block, nullptr);
            }

            vj_heap_free(elem_blocks);
            break;
        }

        case PATTERN_STRUCT: {
            size_t const field_count = pattern->as.struct_pattern.field_count;
            if (field_count == 0) {
                build_jump(builder, success_block);
                break;
            }

            // Create blocks for each field check (except first, uses current insert point)
            IRBasicBlock** field_blocks =
                static_cast<IRBasicBlock**>(vj_heap_calloc(field_count, sizeof(IRBasicBlock*)));
            for (size_t j = 1; j < field_count; j++) {
                field_blocks[j] = ir_builder_create_block(builder, "match.struct_fld");
            }

            for (size_t j = 0; j < field_count; j++) {
                ASTPatternField const* field_pat = &pattern->as.struct_pattern.fields[j];
                ASTPattern* sub_pattern = field_pat->pattern;
                IRBasicBlock* next_success =
                    (j + 1 < field_count) ? field_blocks[j + 1] : success_block;

                if (j > 0) {
                    ir_builder_set_insert_point(builder, field_blocks[j]);
                }

                // Look up field in struct type
                IRType* field_type = ir_type_create_primitive(IR_TYPE_I64);
                size_t field_index = 0;
                bool field_found = false;

                auto const subject_type_view = vj::IRValueView{subject}.type();
                if (subject_type_view.is_struct()) {
                    auto const field_names = subject_type_view.struct_field_names();
                    auto const field_types = subject_type_view.struct_fields();
                    for (size_t k = 0; k < field_names.size() && k < field_types.size(); k++) {
                        if (field_names[k]) {
                            if (strlen(field_names[k]) ==
                                    field_pat->name_length &&
                                strncmp(field_names[k], field_pat->name,
                                        field_pat->name_length) == 0) {
                                field_type = field_types[k];
                                field_index = k;
                                field_found = true;
                                break;
                            }
                        }
                    }
                }

                if (!field_found) {
                    build_jump(builder, fail_block);
                    continue;
                }

                // Shorthand fields only require the field to exist; binding happens in the arm.
                if (!sub_pattern) {
                    build_jump(builder, next_success);
                    continue;
                }

                // Extract field value
                IRInstruction* get_inst = ir_inst_create(IR_STRUCT_GET, field_type);
                IRValue* field_val = ir_builder_create_temp(builder, field_type);
                get_inst->result = field_val;
                field_val->reg.def = get_inst;
                ir_inst_add_operand(get_inst, subject);
                IRValue* idx_val = ir_value_create_const_int((int64_t)field_index, IR_TYPE_I64);
                ir_inst_add_operand(get_inst, idx_val);
                ir_block_append_inst(builder->current_block, get_inst);

                // Recursively compare sub-pattern against extracted field
                generate_pattern_comparison(builder, sub_pattern, field_val, symbols, next_success,
                                            fail_block, nullptr);
            }

            vj_heap_free(field_blocks);
            break;
        }

        case PATTERN_GUARD:
            // Guard handling belongs at the arm level; here just match the inner pattern
            generate_pattern_comparison(builder, pattern->as.guard.pattern, subject, symbols,
                                        success_block, fail_block, semantic_subject_type);
            break;
    }
}

static IRValue* translate_match_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols,
                                     bool discard_result) {
    ASTMatchExpr const* match = &expr->as.match;

    if (match->arm_count == 0) {
        ir_builder_set_error(builder, "Match expression has no arms");
        return nullptr;
    }

    // Evaluate the subject (value being matched)
    IRValue* subject = ir_builder_translate_expr(builder, match->subject, symbols);
    if (!subject) {
        return nullptr;
    }

    // A discarded match has no result storage or result-type allocation.
    IRType* result_type = nullptr;
    if (!discard_result) {
        if (match->arms[0].value) {
            result_type = ir_builder_get_expr_type(builder, match->arms[0].value, symbols);
        }
        if (!result_type) result_type = ir_type_create_primitive(IR_TYPE_I64);
    }

    // Allocate a temporary to store the match result
    IRValue* result_ptr = discard_result ? nullptr : build_alloca(builder, result_type, "match.result");

    // Create blocks for each arm and the merge block
    IRBasicBlock* merge_block = ir_builder_create_block(builder, "match.merge");
    IRBasicBlock** arm_blocks =
        static_cast<IRBasicBlock**>(vj_heap_calloc(match->arm_count, sizeof(IRBasicBlock*)));
    IRBasicBlock* next_test_block = nullptr;

    for (size_t i = 0; i < match->arm_count; i++) {
        char block_name[64];
        snprintf(block_name, sizeof(block_name), "match.arm%zu", i);
        arm_blocks[i] = ir_builder_create_block(builder, block_name);
    }

    // Generate code for each arm using recursive pattern comparison
    for (size_t i = 0; i < match->arm_count; i++) {
        ASTMatchArm const* arm = &match->arms[i];

        // Create test block for this pattern
        char test_name[64];
        snprintf(test_name, sizeof(test_name), "match.test%zu", i);
        IRBasicBlock* test_block = ir_builder_create_block(builder, test_name);

        // Connect from previous block
        if (i == 0) {
            build_jump(builder, test_block);
        } else if (next_test_block) {
            ir_builder_set_insert_point(builder, next_test_block);
            build_jump(builder, test_block);
        }

        ir_builder_set_insert_point(builder, test_block);

        // Extract guard pattern if present
        ASTPattern* base_pattern = arm->pattern;
        ASTExpr* guard_condition = nullptr;
        if (arm->pattern && arm->pattern->kind == PATTERN_GUARD) {
            base_pattern = arm->pattern->as.guard.pattern;
            guard_condition = arm->pattern->as.guard.condition;
        }

        // Pattern comparison may materialize OR bindings in predecessor blocks.
        // Establish the arm scope before generating those blocks so all paths
        // share the same binding slots and they are removed after the arm.
        ir_builder_push_scope(builder);

        // Determine success and fail blocks for pattern comparison
        IRBasicBlock* pattern_success = arm_blocks[i];
        IRBasicBlock* pattern_fail = nullptr;

        if (guard_condition) {
            // Pattern match succeeds → test guard in a separate block
            pattern_success = ir_builder_create_block(builder, "match.guard");
        }

        if (i + 1 < match->arm_count) {
            next_test_block = ir_builder_create_block(builder, "match.next");
            pattern_fail = next_test_block;
        } else {
            pattern_fail = merge_block;
        }

        // Recursively generate pattern comparison (handles all nesting depths)
        Type const* semantic_subject_type =
            ir_builder_get_semantic_expr_type(builder, match->subject, symbols);
        generate_pattern_comparison(builder, base_pattern, subject, symbols, pattern_success,
                                    pattern_fail, semantic_subject_type);

        // Resolve the binding pattern, stripping only the guard wrapper.
        ASTPattern* arm_pattern = arm->pattern;
        if (arm_pattern && arm_pattern->kind == PATTERN_GUARD) {
            arm_pattern = arm_pattern->as.guard.pattern;
        }

        // Handle guard condition
        if (guard_condition) {
            ir_builder_set_insert_point(builder, pattern_success);
            if (arm_pattern) {
                bind_match_pattern_variables(builder, arm_pattern, subject, symbols,
                                             semantic_subject_type);
            }
            IRValue* guard_val = ir_builder_translate_expr(builder, guard_condition, symbols);
            if (guard_val) {
                build_branch(builder, guard_val, arm_blocks[i], pattern_fail);
            } else {
                build_jump(builder, arm_blocks[i]);
            }
        }

        // Generate arm body
        ir_builder_set_insert_point(builder, arm_blocks[i]);

        // For arms without a guard, push scope and bind variables here.
        // For arms with a guard, scope was already pushed and variables were
        // already bound in the guard block above — skip both to avoid duplicates.
        if (!guard_condition) {
            if (arm_pattern) {
                bind_match_pattern_variables(builder, arm_pattern, subject, symbols,
                                             semantic_subject_type);
            }
        }

        if (arm->value) {
            IRValue* arm_result = ir_builder_translate_expr(builder, arm->value, symbols);
            if (!arm_result && (!discard_result || builder->has_error)) {
                ir_builder_pop_scope(builder);
                vj_heap_free(arm_blocks);
                if (!builder->has_error) ir_builder_set_error(builder, "Match arm has no checked result");
                return nullptr;
            }
            if (arm_result && !discard_result) {
                build_store(builder, arm_result, result_ptr);
            }
        } else if (arm->body) {
            if (!ir_builder_translate_stmt(builder, arm->body, symbols)) {
                ir_builder_pop_scope(builder);
                vj_heap_free(arm_blocks);
                if (!builder->has_error) ir_builder_set_error(builder, "Cannot translate checked match arm");
                return nullptr;
            }
        }

        if (!ir_builder_block_has_terminator(builder)) {
            build_jump(builder, merge_block);
        }
        // Pop the arm scope, removing pattern bindings without disturbing
        // outer bindings (e.g., `this`, outer match subjects).
        ir_builder_pop_scope(builder);
    }

    vj_heap_free(arm_blocks);

    // Merge block: load and return result
    ir_builder_set_insert_point(builder, merge_block);
    return discard_result ? nullptr : build_load(builder, result_ptr);
}

// ============================================================================
// Lambda Expression Translation
// ============================================================================

static bool ir_capture_value_belongs_to_function(const IRValue* value,
                                                  const IRFunction* function) {
    if (!value || !function) return false;
    if (value->kind != IR_VALUE_REGISTER || !value->reg.def || !value->reg.def->parent ||
        !value->reg.def->parent->parent) {
        return true;
    }
    return value->reg.def->parent->parent == function;
}

static IRValue* translate_lambda_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    ASTLambdaExpr const* source_lambda = &expr->as.lambda;
    if (!source_lambda->checked_scope ||
        (source_lambda->capture_count && !source_lambda->captures)) {
        ir_builder_set_error(builder, "Lambda lowering requires complete checked capture ownership");
        return nullptr;
    }
    ASTLambdaExpr const* lambda = source_lambda;

    // Generate a unique name for the lambda function
    static int lambda_counter = 0;
    uint32_t module_hash = 2166136261U;
    const char* module_name =
        (builder && builder->module && builder->module->name) ? builder->module->name : "module";
    for (const unsigned char* cursor = (const unsigned char*)module_name; *cursor; ++cursor) {
        module_hash ^= (uint32_t)(*cursor);
        module_hash *= 16777619U;
    }
    char lambda_name[96];
    snprintf(lambda_name, sizeof(lambda_name), "__lambda_%08x_%d", module_hash, lambda_counter++);

    // Save current function context
    IRFunction* outer_function = builder->current_function;
    IRBasicBlock* outer_block = builder->current_block;

    // The checker owns the complete function signature, including contextual parameters.
    if (!lambda->inferred_type || !type_is_function(lambda->inferred_type) ||
        lambda->inferred_type->as.function.param_count != lambda->param_count ||
        !lambda->inferred_type->as.function.return_type ||
        (lambda->param_count && !lambda->inferred_type->as.function.param_types)) {
        ir_builder_set_error(builder, "Lambda lowering requires a complete checked function signature");
        return nullptr;
    }
    for (size_t parameter = 0; parameter < lambda->param_count; ++parameter) {
        if (!lambda->inferred_type->as.function.param_types[parameter] ||
            !lambda->params || !lambda->params[parameter].checked_binding) {
            ir_builder_set_error(builder, "Checked lambda parameter type is missing");
            return nullptr;
        }
    }
    IRType* func_type = ir_builder_ast_type_to_ir(builder, lambda->inferred_type);
    if (!func_type || func_type->kind != IR_TYPE_FUNCTION) {
        ir_builder_set_error(builder, "Cannot lower checked lambda function signature");
        return nullptr;
    }

    // Create IR function for the lambda
    IRFunction* lambda_func = ir_function_create(builder->module, lambda_name, func_type);
    if (!lambda_func) {
        ir_builder_set_error(builder, "Failed to create lambda function");
        return nullptr;
    }
    // Mark as closure if it captures variables
    lambda_func->is_closure = (lambda->capture_count > 0);
    lambda_func->is_async = lambda->is_async;
    lambda_func->capture_count = lambda->capture_count;
    lambda_func->introspection_capture_count = lambda->capture_count;
    lambda_func->capture_metadata_count = lambda->capture_count;

    // Names are diagnostic metadata; checked identities own capture lookup.
    auto& checked_captures = builder->capture_bindings[lambda_func];
    checked_captures.reserve(lambda->capture_count);
    for (size_t i = 0; i < lambda->capture_count; ++i) {
        checked_captures.push_back(lambda->captures[i].checked_binding);
    }

    // Store capture names and types for body translation
    if (lambda->capture_count > 0) {
        lambda_func->capture_names =
            static_cast<char**>(vj_heap_calloc(lambda->capture_count, sizeof(char*)));
        lambda_func->capture_types =
            static_cast<IRType**>(vj_heap_calloc(lambda->capture_count, sizeof(IRType*)));
        lambda_func->capture_mutable =
            static_cast<bool*>(vj_heap_calloc(lambda->capture_count, sizeof(bool)));
        if (!lambda_func->capture_names || !lambda_func->capture_types || !lambda_func->capture_mutable) {
            ir_builder_set_error(builder, "Failed to allocate closure capture metadata");
            return nullptr;
        }
        for (size_t i = 0; i < lambda->capture_count; i++) {
            ASTCapture const* cap = &lambda->captures[i];
            lambda_func->capture_mutable[i] = cap->is_mutable;
            char* name = static_cast<char*>(vj_heap_alloc(cap->name_length + 1));
            if (!name) {
                ir_builder_set_error(builder, "Failed to allocate closure capture name");
                return nullptr;
            }
            memcpy(name, cap->name, cap->name_length);
            name[cap->name_length] = '\0';
            lambda_func->capture_names[i] = name;

            // Consume the declaration identity published by complete body checking.
            const Symbol* cap_sym = cap->checked_binding;
            if (cap_sym && cap_sym->type) {
                lambda_func->capture_types[i] = ir_builder_ast_type_to_ir(builder, cap_sym->type);
                if (!lambda_func->capture_types[i]) {
                    ir_builder_set_error(builder, "Cannot lower checked closure capture type");
                    return nullptr;
                }
                // Object literals are lowered to JSON-backed `any` handles even when
                // an older inferred symbol type still carries aggregate metadata.
                // Capture the value's actual IR representation so member writes keep
                // using the JSON setter instead of being mislowered as struct fields.
                ASTVarDecl const* cap_decl = ir_builder_get_symbol_variable_decl(cap_sym);
                if (cap_decl && cap_decl->initializer) {
                    IRType* initializer_type =
                        ir_builder_get_expr_type(builder, cap_decl->initializer, symbols);
                    if (initializer_type &&
                        vj::IRTypeView{initializer_type}.kind() == vj::IRTypeKindEnum::Any) {
                        lambda_func->capture_types[i] = initializer_type;
                    }
                }
            } else {
                ir_builder_set_error(builder, "Closure capture requires a checked declaration and type");
                return nullptr;
            }
        }
    }

    auto const lambda_type_view = vj::IRTypeView{lambda_func->type};
    auto const lambda_parameters = lambda_type_view.function_parameters();

    // Create parameter values
    for (size_t i = 0; i < lambda->param_count; i++) {
        size_t const param_name_len = lambda->params[i].name_length;
        char* param_name_buf = static_cast<char*>(vj_heap_alloc(param_name_len + 1));
        if (!param_name_buf) {
            continue;
        }
        memcpy(param_name_buf, lambda->params[i].name, param_name_len);
        param_name_buf[param_name_len] = '\0';

        IRType* param_type = lambda_parameters[i];
        IRValue* param_val = ir_value_create_register(param_type, param_name_buf);
        ir_function_add_param(lambda_func, param_val);
        vj_heap_free(param_name_buf);
    }

    {
    // Lambda-local bindings must not survive restoration of the enclosing function.
    struct BindingScope {
        IRBuilder* builder;
        size_t symbols;
        size_t locals;
        ~BindingScope() {
            builder->symbol_map.resize(symbols);
            while (builder->local_vars.size() > locals) {
                vj_heap_free(builder->local_vars.back().name);
                builder->local_vars.pop_back();
            }
        }
    } binding_scope{builder, builder->symbol_map.size(), builder->local_vars.size()};
    // Set up the lambda function for code generation
    builder->current_function = lambda_func;

    // Create entry block (ir_builder_create_block adds it to current_function)
    IRBasicBlock* entry = ir_builder_create_block(builder, "entry");
    ir_builder_set_insert_point(builder, entry);

    // Normalize lambda parameters into ordinary local storage so reads and writes
    // follow the same path as named functions.
    for (size_t i = 0; i < lambda->param_count; i++) {
        size_t param_name_len = lambda->params[i].name_length;
        char param_name_buf[256];
        if (param_name_len >= sizeof(param_name_buf)) {
            param_name_len = sizeof(param_name_buf) - 1;
        }
        memcpy(param_name_buf, lambda->params[i].name, param_name_len);
        param_name_buf[param_name_len] = '\0';

        IRType* param_type = lambda_parameters[i];
        IRValue* alloca = build_alloca(builder, param_type, param_name_buf);
        IRValue* param_val = lambda_func->params[i];
        build_store(builder, param_val, alloca);

        const Symbol* param_sym = lambda->params[i].checked_binding;
        if (param_sym) {
            ir_builder_set_symbol_value(builder, param_sym, alloca);
        }
        ir_builder_set_local_var(builder, param_name_buf, alloca);
    }

    // Generate code for lambda body
    if (lambda->is_expression) {
        // Expression body: evaluate and return
        IRValue* result = ir_builder_translate_expr(builder, lambda->body_expr, symbols);
        if (result) {
            build_return(builder, result);
        } else {
            build_return_void(builder);
        }
    } else {
        // Block body: translate statements
        if (lambda->body_block) {
            ir_builder_translate_stmt(builder, lambda->body_block, symbols);
        }
        // Ensure we have a return if not already terminated
        if (!ir_builder_block_has_terminator(builder)) {
            build_return_void(builder);
        }
    }

    }
    // Restore outer function context
    builder->current_function = outer_function;
    builder->current_block = outer_block;
    ir_builder_set_insert_point(builder, outer_block);

    // Create closure instruction with captures
    // First, collect the captured variable values
    size_t const capture_count = lambda->capture_count;
    IRValue** capture_values = nullptr;
    if (capture_count > 0) {
        capture_values = static_cast<IRValue**>(vj_heap_alloc((capture_count + 1) * sizeof(IRValue*)));

        if (!capture_values) {
            ir_builder_set_error(builder, "Failed to allocate closure capture operands");
            return nullptr;
        }

        // Add captured variables
        for (size_t i = 0; i < capture_count; i++) {
            ASTCapture const* cap = &lambda->captures[i];

            // Resolve storage only by the checked declaration and current owner.
            IRValue* cap_value = ir_builder_get_symbol_value(
                builder, cap->checked_binding);
            if (cap_value && cap_value->kind != IR_VALUE_GLOBAL &&
                !ir_capture_value_belongs_to_function(cap_value, outer_function)) {
                cap_value = nullptr;
            }
            if (!cap_value && outer_function && outer_function->is_closure) {
                for (size_t j = 0; j < outer_function->capture_count; ++j) {
                    if (!ir_capture_matches(builder, outer_function, j, cap->checked_binding)) continue;
                    if (j > static_cast<size_t>(UINT8_MAX)) {
                        vj_heap_free(capture_values);
                        ir_builder_set_error(builder, "Closure capture index exceeds bytecode limit");
                        return nullptr;
                    }
                    IRValue* index = ir_value_create_const_int(static_cast<int64_t>(j), IR_TYPE_I64);
                    IRInstruction* load = ir_inst_create(IR_LOAD_CAPTURE, outer_function->capture_types[j]);
                    ir_inst_add_operand(load, index);
                    cap_value = ir_builder_create_temp(builder, outer_function->capture_types[j]);
                    load->result = cap_value;
                    cap_value->reg.def = load;
                    ir_block_append_inst(builder->current_block, load);
                    break;
                }
            }

            if (cap_value) {
                // Immutable captures do not need a shared stack slot. Materialize their
                // value before the closure escapes so nested native closures never retain
                // a pointer to an outer lambda's dead stack frame. Mutable captures keep
                // the slot identity for shared-upvalue semantics.
                auto const capture_type_view = vj::IRValueView{cap_value}.type();
                if (!cap->is_mutable && capture_type_view.is_pointer() &&
                    capture_type_view.pointee_type()) {
                    IRValue* loaded_capture = build_load(builder, cap_value);
                    if (loaded_capture) {
                        cap_value = loaded_capture;
                    }
                }
                capture_values[i + 1] = cap_value;
            } else {
                vj_heap_free(capture_values);
                ir_builder_set_error(builder, "Unresolved checked closure capture value");
                return nullptr;
            }
        }
    }

    // Create IR_CLOSURE instruction
    IRType* closure_type = nullptr;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    // Callable signatures belong to construction, including escaping values.
    // A later call must not repair a pointer-typed closure's erased signature.
    closure_type = func_type;
#else
    closure_type = ir_type_create_primitive(IR_TYPE_PTR);
#endif
    IRInstruction* closure_inst = ir_inst_create(IR_CLOSURE, closure_type);

    // Add function reference as first operand
    IRValue* func_ref = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    func_ref->kind = IR_VALUE_FUNCTION;
    func_ref->name = vj_heap_strdup(lambda_name);
    func_ref->type = func_type;
        ir_inst_add_operand(closure_inst, func_ref);

    // Add capture values
    if (capture_values) {
        for (size_t i = 0; i < capture_count; i++) {
            ir_inst_add_operand(closure_inst, capture_values[i + 1]);
        }
        vj_heap_free(capture_values);
    }

    // Create result value
    IRValue* result = ir_builder_create_temp(builder, closure_type);
    closure_inst->result = result;
    result->reg.def = closure_inst;

    ir_block_append_inst(builder->current_block, closure_inst);

    return result;
}

// ============================================================================
// Instruction Building Helpers
// ============================================================================

#ifdef VJ_CPP_PRODUCT_EXECUTION
static IRValue* build_string_primitive(IRBuilder* builder, const char* name,
    VJCompilerHostIdentity identity, IRTypeKind result_kind, IRValue* lhs, IRValue* rhs) {
    auto* declaration = ir_find_compiled_function(builder, name);
    IRType* parameters[] = {lhs->type, rhs->type};
    if (!declaration) {
        auto* result_type = ir_type_create_primitive(result_kind);
        if (!result_type) {
            ir_builder_set_error(builder, "Cannot allocate String primitive result type");
            return nullptr;
        }
        auto* signature = ir_type_create_function_ex(result_type, parameters, 2, false);
        if (!signature) {
            ir_builder_set_error(builder, "Cannot allocate String primitive signature");
            return nullptr;
        }
        declaration = ir_function_create(builder->module, name, signature);
        if (!declaration) {
            ir_builder_set_error(builder, "Cannot publish String primitive");
            return nullptr;
        }
        declaration->is_external = true;
        declaration->is_declaration = true;
        declaration->compiler_host_identity = static_cast<uint32_t>(identity);
        for (auto* parameter_type : parameters) {
            auto* parameter = ir_value_create_register(parameter_type, nullptr);
            if (!parameter) {
                ir_builder_set_error(builder, "Cannot publish String primitive parameter");
                return nullptr;
            }
            ir_function_add_param(declaration, parameter);
        }
    } else if (declaration->compiler_host_identity != static_cast<uint32_t>(identity) ||
               !declaration->is_external || !declaration->is_declaration) {
        ir_builder_set_error(builder, "String primitive identity collision");
        return nullptr;
    }
    auto* function = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!function) {
        ir_builder_set_error(builder, "Cannot allocate String primitive reference");
        return nullptr;
    }
    function->kind = IR_VALUE_FUNCTION;
    function->name = vj_heap_strdup(name);
    if (!function->name) {
        vj_heap_free(function);
        ir_builder_set_error(builder, "Cannot allocate String primitive name");
        return nullptr;
    }
    function->type = declaration->type;
    IRValue* arguments[] = {lhs, rhs};
    return build_call(builder, function, arguments, 2, false);
}
#endif

static IRValue* build_binop(IRBuilder* builder, IROpcode op, IRValue* lhs, IRValue* rhs) {
    if (!builder || builder->has_error || !lhs || !rhs || !lhs->type || !rhs->type) return nullptr;
    if (builder && builder->module) {
        ir_module_register_owned_value(builder->module, lhs);
        ir_module_register_owned_value(builder->module, rhs);
    }
    auto const lhs_type_view = vj::IRValueView{lhs}.type();
    auto const rhs_type_view = vj::IRValueView{rhs}.type();
    bool const lhs_is_string =
        lhs_type_view && lhs_type_view.kind() == vj::IRTypeKindEnum::String;
    bool const rhs_is_string =
        rhs_type_view && rhs_type_view.kind() == vj::IRTypeKindEnum::String;

    if (op == IR_ADD && lhs_is_string && rhs_is_string) {
        auto const lhs_view = vj::IRValueView{lhs};
        auto const rhs_view = vj::IRValueView{rhs};
        if (lhs_view.is_constant() && rhs_view.is_constant()) {
            std::string_view const left = lhs_view.constant_string();
            std::string_view const right = rhs_view.constant_string();
            if (right.size() <= SIZE_MAX - left.size()) {
                std::string combined;
                combined.reserve(left.size() + right.size());
                combined.append(left.data(), left.size());
                combined.append(right.data(), right.size());
                return ir_builder_get_or_create_string(
                    builder, combined.data(), combined.size());
            }
        }

#ifdef VJ_CPP_PRODUCT_EXECUTION
        return build_string_primitive(builder, "@vj.runtime.string.concat",
            VJCompilerHostIdentity::StringConcat, IR_TYPE_STRING, lhs, rhs);
#else
        IRType* str_type = ir_type_create_primitive(IR_TYPE_STRING);
        IRType* concat_param_types[] = {str_type, str_type};
        IRType* concat_func_type =
            ir_type_create_function_ex(str_type, concat_param_types, 2, false);

        IRValue* concat_func = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
        if (!concat_func) {
            ir_builder_set_error(builder, "Failed to allocate string concat function");
            return nullptr;
        }

        concat_func->kind = IR_VALUE_FUNCTION;
        concat_func->name = vj_heap_strdup("_string_concat");
        concat_func->type = concat_func_type;

        IRValue* args[] = {lhs, rhs};
        return build_call(builder, concat_func, args, 2, false);
#endif
    }

    bool const lhs_is_float = lhs_type_view.is_float();
    bool const rhs_is_float = rhs_type_view.is_float();
    bool const lhs_is_int = lhs_type_view.is_integer();
    bool const rhs_is_int = rhs_type_view.is_integer();

    auto promote_to_float = [builder](IRValue* value) -> IRValue* {
        IRType* float_type = ir_type_create_primitive(IR_TYPE_F64);
        if (!float_type) { ir_builder_set_error(builder, "Cannot allocate conversion type"); return nullptr; }
        IRInstruction* cast = ir_inst_create(IR_ITOF, float_type);
        if (!cast) { vj_heap_free(float_type); ir_builder_set_error(builder, "Cannot allocate conversion instruction"); return nullptr; }
        ir_block_append_inst(builder->current_block, cast);
        ir_inst_add_operand(cast, value);
        IRValue* result = ir_builder_create_temp(builder, float_type);
        if (!result) { ir_builder_set_error(builder, "Cannot allocate conversion result"); return nullptr; }
        cast->result = result;
        result->reg.def = cast;
        return result;
    };

    if (lhs_is_float && rhs_is_int) {
        rhs = promote_to_float(rhs);
    } else if (rhs_is_float && lhs_is_int) {
        lhs = promote_to_float(lhs);
    }

    if (!lhs || !rhs) return nullptr;
    IRInstruction* inst = ir_inst_create(op, lhs->type);
    if (!inst) { ir_builder_set_error(builder, "Cannot allocate binary instruction"); return nullptr; }
    ir_block_append_inst(builder->current_block, inst);
    ir_inst_add_operand(inst, lhs);
    ir_inst_add_operand(inst, rhs);

    IRValue* result = ir_builder_create_temp(builder, lhs->type);
    if (!result) { ir_builder_set_error(builder, "Cannot allocate binary result"); return nullptr; }
    inst->result = result;
    result->reg.def = inst;
    return result;
}

static IRValue* build_cmp(IRBuilder* builder, IROpcode op, IRValue* lhs, IRValue* rhs) {
    if (!builder || builder->has_error || !lhs || !rhs || !lhs->type || !rhs->type) return nullptr;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (lhs && rhs && lhs->type && rhs->type &&
        lhs->type->kind == IR_TYPE_STRING && rhs->type->kind == IR_TYPE_STRING &&
        (op == IR_CMP_EQ || op == IR_CMP_NE)) {
        // Compiler-owned operation: its private name cannot be a source binding.
        const auto identity = op == IR_CMP_EQ ? VJCompilerHostIdentity::StringEqual
                                              : VJCompilerHostIdentity::StringNotEqual;
        const char* name = op == IR_CMP_EQ ? "@vj.runtime.string.equal"
                                         : "@vj.runtime.string.notEqual";
        return build_string_primitive(builder, name, identity, IR_TYPE_I1, lhs, rhs);
    }
    if (lhs->type->kind == IR_TYPE_STRING && rhs->type->kind == IR_TYPE_STRING &&
        (op == IR_CMP_LT || op == IR_CMP_LE || op == IR_CMP_GT || op == IR_CMP_GE)) {
        auto* ordering = build_string_primitive(builder, "@vj.runtime.string.compare",
            VJCompilerHostIdentity::StringCompare, IR_TYPE_I64, lhs, rhs);
        if (!ordering) return nullptr;
        return build_cmp(builder, op, ordering, ir_value_create_const_int(0, IR_TYPE_I64));
    }
#endif
    auto const lhs_type_view = vj::IRValueView{lhs}.type();
    auto const rhs_type_view = vj::IRValueView{rhs}.type();
    bool const lhs_is_float = lhs_type_view.is_float();
    bool const rhs_is_float = rhs_type_view.is_float();
    bool const lhs_is_int = lhs_type_view.is_integer();
    bool const rhs_is_int = rhs_type_view.is_integer();

    auto promote_to_float = [builder](IRValue* value) -> IRValue* {
        IRType* float_type = ir_type_create_primitive(IR_TYPE_F64);
        if (!float_type) { ir_builder_set_error(builder, "Cannot allocate conversion type"); return nullptr; }
        IRInstruction* cast = ir_inst_create(IR_ITOF, float_type);
        if (!cast) { vj_heap_free(float_type); ir_builder_set_error(builder, "Cannot allocate conversion instruction"); return nullptr; }
        ir_block_append_inst(builder->current_block, cast);
        ir_inst_add_operand(cast, value);
        IRValue* result = ir_builder_create_temp(builder, float_type);
        if (!result) { ir_builder_set_error(builder, "Cannot allocate conversion result"); return nullptr; }
        cast->result = result;
        result->reg.def = cast;
        return result;
    };

    if (lhs_is_float && rhs_is_int) {
        rhs = promote_to_float(rhs);
    } else if (rhs_is_float && lhs_is_int) {
        lhs = promote_to_float(lhs);
    }

    if (!lhs || !rhs) return nullptr;
    IRType* bool_type = ir_type_create_primitive(IR_TYPE_I1);
    if (!bool_type) { ir_builder_set_error(builder, "Cannot allocate comparison type"); return nullptr; }
    IRInstruction* inst = ir_inst_create(op, bool_type);
    if (!inst) { vj_heap_free(bool_type); ir_builder_set_error(builder, "Cannot allocate comparison instruction"); return nullptr; }
    ir_block_append_inst(builder->current_block, inst);
    ir_inst_add_operand(inst, lhs);
    ir_inst_add_operand(inst, rhs);

    IRValue* result = ir_builder_create_temp(builder, bool_type);
    if (!result) { ir_builder_set_error(builder, "Cannot allocate comparison result"); return nullptr; }
    inst->result = result;
    result->reg.def = inst;
    return result;
}

static IRValue* build_load(IRBuilder* builder, IRValue* ptr) {
    auto const ptr_type_view = vj::IRValueView{ptr}.type();
    if (!ptr_type_view.is_pointer()) {
        return nullptr;
    }
    IRType* value_type = const_cast<IRType*>(ptr_type_view.pointee_type().raw());
    if (!builder || builder->has_error || !value_type) return nullptr;
    IRInstruction* inst = ir_inst_create(IR_LOAD, value_type);
    if (!inst) { ir_builder_set_error(builder, "Cannot allocate load instruction"); return nullptr; }
    ir_block_append_inst(builder->current_block, inst);
    ir_inst_add_operand(inst, ptr);

    IRValue* result = ir_builder_create_temp(builder, value_type);
    if (!result) { ir_builder_set_error(builder, "Cannot allocate load result"); return nullptr; }
    inst->result = result;
    result->reg.def = inst;
    return result;
}

static void build_store(IRBuilder* builder, IRValue* value, IRValue* ptr) {
    if (!builder || builder->has_error || !value || !ptr) return;
    IRInstruction* inst = ir_inst_create(IR_STORE, nullptr);
    if (!inst) { ir_builder_set_error(builder, "Cannot allocate store instruction"); return; }
    ir_inst_add_operand(inst, value);
    ir_inst_add_operand(inst, ptr);

    ir_block_append_inst(builder->current_block, inst);
}

static IRValue* build_alloca(IRBuilder* builder, IRType* type, const char* name) {
    if (!builder || builder->has_error || !type) return nullptr;
    IRType* ptr_type = ir_type_create_pointer(type);
    if (!ptr_type) { ir_builder_set_error(builder, "Cannot allocate local pointer type"); return nullptr; }
    IRInstruction* inst = ir_inst_create(IR_ALLOCA, ptr_type);
    if (!inst) { vj_heap_free(ptr_type); ir_builder_set_error(builder, "Cannot allocate local instruction"); return nullptr; }

    IRBasicBlock* entry = builder->current_function ? builder->current_function->entry_block
                                                     : nullptr;
    if (entry) {
        // Function-local storage is defined before every control-flow block that
        // may reference it. This also gives native backends a canonical LLVM
        // value before translating cross-block pattern and catch bindings.
        ir_block_prepend_inst(entry, inst);
    } else {
        ir_block_append_inst(builder->current_block, inst);
    }
    IRValue* result = ir_value_create_register(ptr_type, name);
    if (!result) { ir_builder_set_error(builder, "Cannot allocate local value"); return nullptr; }
    inst->result = result;
    result->reg.def = inst;
    return result;
}

static void build_jump(IRBuilder* builder, IRBasicBlock* target) {
    if (!builder || builder->has_error || !target) return;
    IRInstruction* inst = ir_inst_create(IR_JUMP, nullptr);
    IRValue* target_value = static_cast<IRValue*>(vj_heap_calloc(1, sizeof(IRValue)));
    if (!inst || !target_value) {
        vj_heap_free(inst);
        vj_heap_free(target_value);
        ir_builder_set_error(builder, "Cannot allocate jump instruction");
        return;
    }
    target_value->kind = IR_VALUE_BASIC_BLOCK;
    target_value->bb.block = target;
    ir_inst_add_operand(inst, target_value);
    inst->branch.true_block = target;
    inst->branch.false_block = nullptr;
    inst->branch.condition = nullptr;

    ir_block_append_inst(builder->current_block, inst);
}

static void build_branch(IRBuilder* builder, IRValue* cond, IRBasicBlock* true_bb,
                         IRBasicBlock* false_bb) {
    if (!builder || builder->has_error || !cond || !true_bb || !false_bb) return;
    IRInstruction* inst = ir_inst_create(IR_BRANCH, nullptr);
    if (!inst) { ir_builder_set_error(builder, "Cannot allocate branch instruction"); return; }
    inst->branch.condition = cond;
    inst->branch.true_block = true_bb;
    inst->branch.false_block = false_bb;

    ir_block_append_inst(builder->current_block, inst);
}

static void build_return(IRBuilder* builder, IRValue* value) {
    if (builder && builder->module) {
        ir_module_register_owned_value(builder->module, value);
    }
    IRInstruction* inst = ir_inst_create(IR_RET, nullptr);
    ir_inst_add_operand(inst, value);

    ir_block_append_inst(builder->current_block, inst);
}

static void build_return_void(IRBuilder* builder) {
    IRInstruction* inst = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(builder->current_block, inst);
}

static bool ir_call_is_await_boundary(const IRValue* function) {
    if (!function || !function->name) return false;
    std::string_view const name(function->name);
    return name == "_promise_await_call" || name == "_promise_await_value" ||
           name == "awaitCall" || name == "awaitValue" ||
           (name.size() > 12 && name.ends_with("::awaitValue")) ||
           (name.size() > 11 && name.ends_with("::awaitCall"));
}

static void ir_finalize_async_call_boundaries(IRModule* module) {
    if (!module) return;

    bool changed = true;
    while (changed) {
        changed = false;
        for (IRFunction* owner = module->first_function; owner; owner = owner->next) {
            for (IRBasicBlock* block = owner->first_block; block; block = block->next) {
                for (IRInstruction* instruction = block->first_inst; instruction;
                     instruction = instruction->next) {
                    if (instruction->opcode != IR_CALL || !instruction->call.function) {
                        continue;
                    }
                    const IRValue* target = instruction->call.function;
                    bool target_is_async = vj_function_effect_has(
                        target->function_effects, VJ_FUNCTION_EFFECT_ASYNC);
                    bool target_has_await_points = false;
                    if (target->name) {
                        for (const IRFunction* candidate = module->first_function; candidate;
                             candidate = candidate->next) {
                            if (candidate->name && strcmp(candidate->name, target->name) == 0) {
                                target_is_async = target_is_async || candidate->is_async ||
                                    candidate->has_async_calls;
                                target_has_await_points = candidate->has_await_points;
                                break;
                            }
                        }
                    }
                    // A lowered async wrapper only schedules the suspendable
                    // body and returns its Promise. It does not own a park
                    // point, so the scheduling bridge must not contaminate
                    // its synchronous tier metadata.
                    bool const owner_is_async_wrapper = owner->is_async_wrapper;
                    if (target_is_async && !owner->has_async_calls &&
                        !owner_is_async_wrapper) {
                        owner->has_async_calls = true;
                        changed = true;
                    }
                    if (target_has_await_points && !owner->has_await_points) {
                        owner->has_await_points = true;
                        changed = true;
                    }
                }
            }
        }
    }
}

static IRValue* build_call(IRBuilder* builder, IRValue* func, IRValue** args, size_t arg_count,
                           [[maybe_unused]] bool discard_result) {
    IRFunctionProfileScope instruction_profile(nullptr, func ? func->name : nullptr);
    instruction_profile.setKind("call-instruction");
    // Get return type from function type, with null checks
    IRType* return_type = ir_type_create_primitive(IR_TYPE_VOID);
    auto const func_type_view = vj::IRValueView{func}.type();
    if (func_type_view.is_function() && func_type_view.function_return_type()) {
        return_type = const_cast<IRType*>(func_type_view.function_return_type().raw());
    }

    IRInstruction* inst = ir_inst_create(IR_CALL, return_type);
    inst->call.function = func;
    if (builder->current_function && ir_call_is_await_boundary(func)) {
        builder->current_function->has_await_points = true;
    }
    if (func && func->kind == IR_VALUE_FUNCTION) {
        inst->call.effect = func->function_effect;
        bool target_is_async = vj_function_effect_has(
            func->function_effects, VJ_FUNCTION_EFFECT_ASYNC);
        if (!target_is_async && builder->module && func->name) {
            const IRFunction* candidate = ir_find_compiled_function(builder, func->name);
            if (candidate) target_is_async = candidate->is_async;
        }
        bool const current_is_async_wrapper =
            builder->current_ast_function && builder->current_ast_function->is_async_wrapper;
        if (builder->current_function && target_is_async && !current_is_async_wrapper) {
            builder->current_function->has_async_calls = true;
        }
    }
    inst->call.args = nullptr;
    if (arg_count > 0) {
        inst->call.args = static_cast<IRValue**>(vj_heap_alloc(arg_count * sizeof(IRValue*)));
        if (!inst->call.args || !args) {
            vj_heap_free(inst->call.args);
            inst->call.args = nullptr;
            return nullptr;
        }
        memcpy(reinterpret_cast<void*>(inst->call.args), reinterpret_cast<const void*>(args),
               arg_count * sizeof(IRValue*));
    }
    inst->call.arg_count = arg_count;

    IRValue* result = nullptr;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    // A typed call retains its result definition even when source ignores it.
    // Void alone has no SSA result; discard does not change a call's signature.
    if (!vj::IRTypeView{return_type}.is_void()) {
#else
    if (!discard_result && !vj::IRTypeView{return_type}.is_void()) {
#endif
        result = ir_builder_create_temp(builder, return_type);
        inst->result = result;
        result->reg.def = inst;
    }

    ir_block_append_inst(builder->current_block, inst);
    return result;
}

static bool ir_builder_lambda_is_variadic(const ASTLambdaExpr* lambda) {
    return (lambda != nullptr) && lambda->param_count > 0 && (lambda->params != nullptr) &&
           lambda->params[lambda->param_count - 1].is_variadic;
}

static IRValue* materialize_aggregate_call_result(IRBuilder* builder, ASTExpr* expr,
                                                  IRValue* val, const char* slot_name) {
    if (!builder || !expr || !val || !val->type) {
        return val;
    }
    if (expr->type != EXPR_CALL || !vj::IRValueView{val}.type().is_struct()) {
        return val;
    }

    IRValue* slot = build_alloca(builder, val->type, slot_name ? slot_name : "call.struct");
    if (!slot) {
        return nullptr;
    }
    build_store(builder, val, slot);
    return build_load(builder, slot);
}

// ============================================================================
// Type Conversion
// ============================================================================

static size_t ir_builder_append_type_identity(Type* type, char* buffer, size_t capacity,
                                               size_t offset) {
    if (!type || !buffer || offset >= capacity) {
        return offset;
    }
    Type const* resolved = type_resolve(type);
    if (!resolved) {
        return offset;
    }
    const auto resolved_view = vj::TypeView(resolved);
    if (resolved_view.kind() == vj::TypeKindEnum::Struct) {
        const auto struct_name = resolved_view.name();
        const auto applied_arguments = resolved_view.struct_applied_arguments();
        int const written =
            snprintf(buffer + offset, capacity - offset, "%.*s",
                     (int)struct_name.size(), struct_name.data());
        if (written < 0) return offset;
        offset += (size_t)written;
        if (!applied_arguments.empty() && offset < capacity) {
            int const open = snprintf(buffer + offset, capacity - offset, "<");
            if (open < 0) return offset;
            offset += (size_t)open;
            for (size_t i = 0; i < applied_arguments.size(); ++i) {
                if (i > 0 && offset < capacity) {
                    int const comma = snprintf(buffer + offset, capacity - offset, ",");
                    if (comma < 0) return offset;
                    offset += (size_t)comma;
                }
                offset = ir_builder_append_type_identity(
                    const_cast<Type*>(applied_arguments[i]), buffer, capacity, offset);
            }
            if (offset < capacity) {
                int const close = snprintf(buffer + offset, capacity - offset, ">");
                if (close > 0) offset += (size_t)close;
            }
        }
        return offset;
    }

    char type_text[256];
    type_to_string(resolved, type_text, sizeof(type_text));
    int const written = snprintf(buffer + offset, capacity - offset, "%s", type_text);
    return written > 0 ? offset + (size_t)written : offset;
}

static IRType* ir_builder_canonical_primitive_type(IRBuilder* builder, IRTypeKind kind) {
    if (!builder || kind < IR_TYPE_VOID || (kind > IR_TYPE_NULL && kind != IR_TYPE_BYTES)) {
        return ir_type_create_primitive(kind);
    }

    IRType*& cached = builder->canonical_primitive_types[static_cast<size_t>(kind)];
    if (!cached) {
        cached = ir_type_create_primitive(kind);
        if (cached) {
            ir_builder_track_type(builder, cached);
        }
    }
    return cached;
}

static IRType* ir_builder_convert_checked_type(IRBuilder* builder, Type* ast_type,
                                              bool ignore_nullable);

IRType* ir_builder_ast_type_to_ir(IRBuilder* builder, Type* ast_type) {
    return ir_builder_convert_checked_type(builder, ast_type, false);
}

static IRType* ir_builder_convert_checked_type(IRBuilder* builder, Type* ast_type,
                                              bool ignore_nullable) {
    if (!ast_type) {
        return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
    }

    const vj::TypeView type_view(ast_type);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (!ignore_nullable && (type_view.flags() & TYPE_FLAG_NULLABLE)) {
        if (!builder) return nullptr;
        for (const auto& entry : builder->nullable_type_cache)
            if (entry.first == ast_type) return entry.second;
        auto* optional = ir_type_create_primitive(IR_TYPE_NULLABLE);
        if (!optional) { ir_builder_set_error(builder, "Cannot allocate checked nullable type"); return nullptr; }
        builder->nullable_type_cache.emplace_back(ast_type, optional);
        ir_builder_track_type(builder, optional);
        optional->nullable_inner = ir_builder_convert_checked_type(builder, ast_type, true);
        return optional->nullable_inner ? optional : nullptr;
    }
#else
    (void)ignore_nullable;
    if ((type_view.flags() & TYPE_FLAG_NULLABLE) &&
        type_view.kind() != vj::TypeKindEnum::Interface) {
        return ir_builder_canonical_primitive_type(builder, IR_TYPE_ANY);
    }
#endif

    TypeKind const type_kind = static_cast<TypeKind>(type_view.kind());
    switch (type_kind) {
        case TYPE_VOID:
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
        case TYPE_BOOL:
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_I1);
        case TYPE_INT:
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_I64);
        case TYPE_FLOAT:
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_F64);
        case TYPE_STRING:
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_STRING);
        case TYPE_BYTES:
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_BYTES);

        case TYPE_POINTER: {
            const TypePointer* pointer_info = type_view.as_pointer();
            IRType* pointee = ir_builder_ast_type_to_ir(
                builder, pointer_info ? pointer_info->pointee_type : nullptr);
            return ir_type_create_pointer(pointee);
        }

        case TYPE_ARRAY: {
            const TypeArray* array_info = type_view.as_array();
            IRType* elem = ir_builder_ast_type_to_ir(
                builder, array_info ? array_info->element_type : nullptr);
            return ir_builder_declared_array_type(builder, elem, array_info ? array_info->size : -1);
        }

        case TYPE_STRUCT: {
            const auto struct_fields = type_view.struct_fields();
            const auto struct_name = type_view.name();
            Type const* resolved_struct = type_resolve(ast_type);
            Type const* cache_key = resolved_struct ? resolved_struct : ast_type;
            if (builder && cache_key) {
                for (const auto& entry : builder->metadata_type_cache) {
                    if (entry.first == cache_key) {
                        return entry.second;
                    }
                }
            }

            // Create IR struct type
            IRType* ir_struct = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
            if (!ir_struct) {
                ir_builder_set_error(builder, "Failed to allocate IR struct type");
                return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
            }
            ir_struct->kind = IR_TYPE_STRUCT;
            ir_struct->semantic_type = ast_type;
            if (resolved_struct && resolved_struct->kind == TYPE_STRUCT) {
                const TypeStruct& declaration = resolved_struct->as.structure;
                if (declaration.defining_module_path) {
                    ir_struct->defining_module_path =
                        vj_heap_strdup(declaration.defining_module_path);
                    if (!ir_struct->defining_module_path) {
                        ir_builder_set_error(builder, "Failed to retain IR struct origin");
                        vj_heap_free(ir_struct);
                        return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
                    }
                }
                ir_struct->declaration_offset = declaration.declaration_offset;
                ir_struct->has_declaration_offset = declaration.has_declaration_offset;
            }
            if (!struct_name.empty()) {
                char identity[512] = {0};
                ir_builder_append_type_identity(ast_type, identity, sizeof(identity), 0);
                ir_struct->name_length = strlen(identity);
                ir_struct->name = static_cast<char*>(
                    vj_heap_alloc(ir_struct->name_length + 1));
                if (ir_struct->name) {
                    memcpy(ir_struct->name, identity, ir_struct->name_length);
                    ir_struct->name[ir_struct->name_length] = '\0';
                }
            }
            const auto applied_arguments = type_view.struct_applied_arguments();
            if (!applied_arguments.empty()) {
                ir_struct->nominal_type_args = static_cast<IRType**>(
                    vj_heap_calloc(applied_arguments.size(), sizeof(IRType*)));
                if (!ir_struct->nominal_type_args) {
                    ir_builder_set_error(builder, "Failed to retain IR generic arguments");
                    vj_heap_free(ir_struct->name);
                    vj_heap_free(ir_struct->defining_module_path);
                    vj_heap_free(ir_struct);
                    return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
                }
                ir_struct->nominal_type_arg_count = applied_arguments.size();
            }
            ir_struct->struct_type.field_count = struct_fields.size();

            // Allocate arrays for field names and types
            if (!struct_fields.empty()) {
                ir_struct->struct_type.field_names = static_cast<char**>(
                    vj_heap_calloc(struct_fields.size(), sizeof(char*)));
                ir_struct->struct_type.field_types = static_cast<IRType**>(
                    vj_heap_calloc(struct_fields.size(), sizeof(IRType*)));

                if (!ir_struct->struct_type.field_names || !ir_struct->struct_type.field_types) {
                    ir_builder_set_error(builder, "Failed to allocate struct field arrays");
                    vj_heap_free(ir_struct->struct_type.field_names);
                    vj_heap_free(ir_struct->struct_type.field_types);
                    vj_heap_free(ir_struct->name);
                    vj_heap_free(ir_struct->defining_module_path);
                    vj_heap_free(ir_struct->nominal_type_args);
                    vj_heap_free(ir_struct);
                    return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
                }

                if (builder && cache_key) {
                    builder->metadata_type_cache.emplace_back(cache_key, ir_struct);
                }

                // Convert each field type
                for (size_t i = 0; i < struct_fields.size(); i++) {
                    const TypeField& field = struct_fields[i];

                    // Copy field name
                    if (field.name && field.name_length > 0) {
                        char* name = static_cast<char*>(vj_heap_alloc(field.name_length + 1));
                        if (name) {
                            memcpy(name, field.name, field.name_length);
                            name[field.name_length] = '\0';
                            ir_struct->struct_type.field_names[i] = name;
                        }
                    }

                    // Convert field type
                    ir_struct->struct_type.field_types[i] =
                        ir_builder_ast_type_to_ir(builder, field.type);
                }
            } else if (builder && cache_key) {
                builder->metadata_type_cache.emplace_back(cache_key, ir_struct);
            }

            for (size_t index = 0; index < applied_arguments.size(); ++index) {
                ir_struct->nominal_type_args[index] = ir_builder_ast_type_to_ir(
                    builder, const_cast<Type*>(applied_arguments[index]));
            }
#ifdef VJ_CPP_PRODUCT_EXECUTION
            const auto* enumeration = resolved_struct && resolved_struct->kind == TYPE_STRUCT
                ? resolved_struct->as.structure.enum_declaration : nullptr;
            if (enumeration) {
                ir_struct->is_checked_variant = true;
                ir_builder_track_type(builder, ir_struct);
                if (enumeration->variant_count) {
                    ir_struct->checked_variants = static_cast<IRCheckedVariantAlternative*>(
                        vj_heap_calloc(enumeration->variant_count, sizeof(IRCheckedVariantAlternative)));
                    if (!ir_struct->checked_variants) {
                        ir_builder_set_error(builder, "Cannot allocate checked enum alternatives"); return nullptr;
                    }
                }
                ir_struct->checked_variant_count = enumeration->variant_count;
                for (size_t i=0; i<enumeration->variant_count; ++i) {
                    const auto& variant = enumeration->variants[i];
                    auto& alternative = ir_struct->checked_variants[i];
                    alternative.tag = static_cast<std::int64_t>(i);
                    alternative.name = static_cast<char*>(vj_heap_alloc(variant.name_length+1));
                    if (!alternative.name) {
                        ir_builder_set_error(builder, "Cannot retain checked enum alternative name"); return nullptr;
                    }
                    memcpy(alternative.name, variant.name, variant.name_length);
                    alternative.name[variant.name_length] = '\0';
                    alternative.payload = ir_builder_enum_payload_type(builder, &variant, enumeration, resolved_struct);
                    if (!alternative.payload) return nullptr;
                    ir_builder_track_type(builder, alternative.payload);
                }
            }
#endif
            return ir_struct;
        }

        case TYPE_FUNCTION: {
            const TypeFunction* function_info = type_view.as_function();
            if (!function_info) {
                return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
            }

            Type const* cache_key = type_resolve(ast_type);
            if (builder && cache_key) {
                for (const auto& entry : builder->metadata_type_cache) {
                    if (entry.first == cache_key) {
                        return entry.second;
                    }
                }
            }

            // Convert function type properly
            Type* ret_type = function_info->return_type;
            IRType* ir_return_type = ret_type ? ir_builder_ast_type_to_ir(builder, ret_type)
                                              : ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);

            // Convert parameter types
            IRType** ir_param_types = nullptr;
            size_t const param_count = function_info->param_count;
            if (param_count > 0 && function_info->param_types) {
                ir_param_types = static_cast<IRType**>(vj_heap_alloc(param_count * sizeof(IRType*)));
                if (ir_param_types) {
                    for (size_t i = 0; i < param_count; i++) {
                        if (function_info->param_types[i]) {
                            ir_param_types[i] = ir_builder_ast_type_to_ir(
                                builder, function_info->param_types[i]);
                        } else {
                            // Unresolved param type from cross-module import — use generic ptr
                            ir_param_types[i] =
                                ir_builder_canonical_primitive_type(builder, IR_TYPE_PTR);
                        }
                    }
                }
            } else if (param_count > 0) {
                // param_types array is NULL but param_count > 0 — allocate generic ptrs
                ir_param_types = static_cast<IRType**>(vj_heap_alloc(param_count * sizeof(IRType*)));
                if (ir_param_types) {
                    for (size_t i = 0; i < param_count; i++) {
                        ir_param_types[i] =
                            ir_builder_canonical_primitive_type(builder, IR_TYPE_PTR);
                    }
                }
            }

            IRType* func_type = ir_type_create_function_ex(
                ir_return_type, ir_param_types, param_count, function_info->is_variadic);
            vj_heap_free(ir_param_types);
            if (builder && cache_key && func_type) {
                builder->metadata_type_cache.emplace_back(cache_key, func_type);
                ir_builder_track_type(builder, func_type);
            }
            return func_type;
        }

        case TYPE_NULL:
#ifdef VJ_CPP_PRODUCT_EXECUTION
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_NULL);
#else
            return ir_type_create_pointer(
                ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID));
#endif

        case TYPE_ANY:
        case TYPE_OBJECT:
        case TYPE_VAR:
            // VLDD-005 locked: semantic TYPE_OBJECT is dynamic-tag only.
            // IR/runtime share the boxed VjValue / IR_TYPE_ANY ABI with any;
            // there is no separate IR_TYPE_OBJECT machine type in this phase.
            // Generic functions use tagged dynamic values until product-path
            // monomorphization is connected. An integer placeholder corrupts
            // non-integer instantiations in native code.
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_ANY);

        case TYPE_INTERFACE:
            // Interface types map to pointer (vtable pointer)
            {
                if (builder) {
                    for (const auto& entry : builder->metadata_type_cache) {
                        if (entry.first == ast_type) return entry.second;
                    }
                }
                const auto interface_name = type_view.name();
                IRType* interface_ir = ir_type_create_pointer(
                    ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID));
                if (interface_ir) {
                    interface_ir->metadata_kind = static_cast<uint8_t>(VJ_TYPE_INTERFACE + 1);
                    interface_ir->semantic_type = ast_type;
                    const TypeInterface& declaration = ast_type->as.interface_type;
                    if (declaration.defining_module_path) {
                        interface_ir->defining_module_path =
                            vj_heap_strdup(declaration.defining_module_path);
                        if (!interface_ir->defining_module_path) {
                            ir_builder_set_error(builder, "Failed to retain IR interface origin");
                            vj_heap_free(interface_ir);
                            return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
                        }
                    }
                    interface_ir->declaration_offset = declaration.declaration_offset;
                    interface_ir->has_declaration_offset = declaration.has_declaration_offset;
                    if (!interface_name.empty()) {
                        interface_ir->name_length = interface_name.size();
                        interface_ir->name = static_cast<char*>(
                            vj_heap_alloc(interface_ir->name_length + 1));
                        if (!interface_ir->name) {
                            ir_builder_set_error(builder, "Failed to retain IR interface name");
                            vj_heap_free(interface_ir->defining_module_path);
                            vj_heap_free(interface_ir);
                            return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
                        }
                        memcpy(interface_ir->name, interface_name.data(),
                               interface_ir->name_length);
                        interface_ir->name[interface_ir->name_length] = '\0';
                    }
                    const auto applied_arguments = type_view.interface_applied_arguments();
                    if (!applied_arguments.empty()) {
                        interface_ir->nominal_type_args = static_cast<IRType**>(
                            vj_heap_calloc(applied_arguments.size(), sizeof(IRType*)));
                        if (!interface_ir->nominal_type_args) {
                            ir_builder_set_error(builder, "Failed to retain IR interface arguments");
                            vj_heap_free(interface_ir->name);
                            vj_heap_free(interface_ir->defining_module_path);
                            vj_heap_free(interface_ir);
                            return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);
                        }
                        interface_ir->nominal_type_arg_count = applied_arguments.size();
                    }
                    if (builder) {
                        builder->metadata_type_cache.emplace_back(ast_type, interface_ir);
                    }
                    for (size_t index = 0; index < applied_arguments.size(); ++index) {
                        interface_ir->nominal_type_args[index] = ir_builder_ast_type_to_ir(
                            builder, const_cast<Type*>(applied_arguments[index]));
                    }
                }
                return interface_ir;
            }

        case TYPE_UNION:
#ifdef VJ_CPP_PRODUCT_EXECUTION
        {
            if (!builder) return nullptr;
            for (const auto& entry : builder->metadata_type_cache)
                if (entry.first == ast_type) return entry.second;
            const auto* variants = type_view.as_union();
            if (!variants || !variants->variant_count || !variants->variants) {
                ir_builder_set_error(builder, "Invalid checked union alternatives"); return nullptr;
            }
            auto* sum = ir_type_create_primitive(IR_TYPE_UNION);
            if (!sum) { ir_builder_set_error(builder, "Cannot allocate checked union type"); return nullptr; }
            sum->union_type.variants = static_cast<IRType**>(vj_heap_calloc(variants->variant_count, sizeof(IRType*)));
            if (!sum->union_type.variants) { vj_heap_free(sum); ir_builder_set_error(builder, "Cannot allocate checked alternatives"); return nullptr; }
            sum->union_type.variant_count = variants->variant_count;
            builder->metadata_type_cache.emplace_back(ast_type, sum);
            ir_builder_track_type(builder, sum);
            for (size_t index = 0; index < variants->variant_count; ++index) {
                if (!variants->variants[index]) {
                    ir_builder_set_error(builder, "Missing checked union alternative"); return nullptr;
                }
                sum->union_type.variants[index] = ir_builder_ast_type_to_ir(builder, variants->variants[index]);
                if (!sum->union_type.variants[index]) return nullptr;
            }
            return sum;
        }
#else
            // Union values use the same tagged representation as any. Keeping
            // the dynamic type explicit is required for array reads and
            // equality operations in the native backend.
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_ANY);
#endif

        case TYPE_REFERENCE:
            // Reference types map to pointers
            if (const TypeReference* reference_info = type_view.as_reference();
                reference_info && reference_info->referenced_type) {
                IRType* referee =
                    ir_builder_ast_type_to_ir(builder, reference_info->referenced_type);
                return ir_type_create_pointer(referee);
            }
            return ir_type_create_pointer(
                ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID));

        case TYPE_NEVER:
            // Never type (divergent) maps to void
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);

        case TYPE_TASK: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (!builder || !ast_type->as.task.result_type) {
                ir_builder_set_error(builder, "Task has no checked completion type");
                return nullptr;
            }
            for (const auto& entry : builder->metadata_type_cache)
                if (entry.first == ast_type) return entry.second;
            IRType* task = ir_type_create_primitive(IR_TYPE_TASK);
            if (!task) {
                ir_builder_set_error(builder, "Cannot allocate checked Task type");
                return nullptr;
            }
            builder->metadata_type_cache.emplace_back(ast_type, task);
            ir_builder_track_type(builder, task);
            task->task_result = ir_builder_ast_type_to_ir(builder, ast_type->as.task.result_type);
            return task->task_result ? task : nullptr;
#else
            ir_builder_set_error(builder, "Task requires the C++ checked execution path");
            return nullptr;
#endif
        }

        case TYPE_ALIAS:
            // Type alias - resolve to the aliased type
            if (const TypeAlias* alias_info = type_view.as_alias();
                alias_info && alias_info->aliased_type) {
                return ir_builder_ast_type_to_ir(builder, alias_info->aliased_type);
            }
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);

        case TYPE_UNKNOWN:
            // Unknown semantic types are still valid during cross-module
            // signature recovery and inference. Preserve their dynamic ABI;
            // an integer placeholder corrupts non-integer values in native
            // calls. Truly unresolved named types are rejected separately by
            // ir_builder_resolve_type_name().
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_ANY);

        case TYPE_ERROR:
            return ir_builder_canonical_primitive_type(builder, IR_TYPE_VOID);

        default:
            ir_builder_set_error(builder, "Unsupported type conversion");
            return ir_type_create_primitive(IR_TYPE_VOID);
    }
}

// Nested graph visits are counted individually; elapsed time counts only the
// outer registration so recursive traversal is never added twice.
class IRTypeRegistrationProfileScope final {
public:
    IRTypeRegistrationProfileScope() : enabled_(ir_function_profile_state.enabled) {
        if (!enabled_) return;
        auto& state = ir_function_profile_state;
        ++state.type_registration_calls;
        outer_ = state.type_registration_depth++ == 0;
        if (outer_) started_ = std::chrono::steady_clock::now();
    }
    ~IRTypeRegistrationProfileScope() {
        if (!enabled_) return;
        auto& state = ir_function_profile_state;
        --state.type_registration_depth;
        if (outer_) state.type_registration_nanoseconds += static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - started_).count());
    }
private:
    bool enabled_;
    bool outer_ = false;
    std::chrono::steady_clock::time_point started_{};
};

static void ir_builder_track_type(IRBuilder* builder, IRType* type) {
    if (!builder || !builder->module || !type) return;
    IRTypeRegistrationProfileScope profile;
    for (size_t index = 0; index < builder->module->type_count; ++index) {
        if (builder->module->types[index] == type) {
            if (ir_function_profile_state.enabled)
                ir_function_profile_state.type_pointer_comparisons += index + 1;
            return;
        }
    }
    if (ir_function_profile_state.enabled)
        ir_function_profile_state.type_pointer_comparisons += builder->module->type_count;
    IRType** types = static_cast<IRType**>(vj_heap_realloc(
        builder->module->types,
        (builder->module->type_count + 1) * sizeof(IRType*)));
    if (!types) {
        ir_builder_set_error(builder, "Failed to retain IR type metadata");
        return;
    }
    if (ir_function_profile_state.enabled)
        ++ir_function_profile_state.type_registration_allocations;
    builder->module->types = types;
    builder->module->types[builder->module->type_count++] = type;

    auto const type_view = vj::IRTypeView{type};
    switch (type_view.kind()) {
        case vj::IRTypeKindEnum::Nullable:
            ir_builder_track_type(builder, type->nullable_inner);
            break;
        case vj::IRTypeKindEnum::Union:
            for (size_t index = 0; type->union_type.variants && index < type->union_type.variant_count; ++index)
                ir_builder_track_type(builder, type->union_type.variants[index]);
            break;
        case vj::IRTypeKindEnum::Ptr:
            ir_builder_track_type(
                builder, const_cast<IRType*>(type_view.pointee_type().raw()));
            break;
        case vj::IRTypeKindEnum::Array:
            ir_builder_track_type(
                builder, const_cast<IRType*>(type_view.array_element_type().raw()));
            break;
        case vj::IRTypeKindEnum::Struct:
            for (size_t i=0; type->checked_variants && i<type->checked_variant_count; ++i)
                ir_builder_track_type(builder, type->checked_variants[i].payload);
            for (IRType* field_type : type_view.struct_fields()) {
                ir_builder_track_type(builder, field_type);
            }
            break;
        case vj::IRTypeKindEnum::Function:
            ir_builder_track_type(
                builder, const_cast<IRType*>(type_view.function_return_type().raw()));
            for (IRType* param_type : type_view.function_parameters()) {
                ir_builder_track_type(builder, param_type);
            }
            break;
        default:
            break;
    }
}

IRType* ir_builder_get_expr_type(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    IRFunctionProfileScope type_profile(nullptr, nullptr);
    type_profile.setKind("expression-ir-type");
    if (!expr) {
        return ir_type_create_primitive(IR_TYPE_VOID);
    }

    bool prefer_symbol_interface_type = false;
    if (expr->type == EXPR_IDENTIFIER && expr->inferred_type) {
        char identifier_name[256];
        size_t const identifier_length = expr->as.identifier.length < sizeof(identifier_name) - 1
                                             ? expr->as.identifier.length
                                             : sizeof(identifier_name) - 1;
        memcpy(identifier_name, expr->as.identifier.name, identifier_length);
        identifier_name[identifier_length] = '\0';
        Symbol const* identifier_symbol = expr->as.identifier.checked_binding;
        if (!identifier_symbol) {
            identifier_symbol = symbol_table_lookup(symbols, identifier_name);
        }
        Type const* inferred_type = type_resolve(expr->inferred_type);
        Type const* symbol_type = identifier_symbol && identifier_symbol->type
                                      ? type_resolve(identifier_symbol->type)
                                      : nullptr;
        prefer_symbol_interface_type = (inferred_type != nullptr) && (symbol_type != nullptr) &&
                                       vj::TypeView(inferred_type).kind() ==
                                           vj::TypeKindEnum::Interface &&
                                       vj::TypeView(symbol_type).kind() ==
                                           vj::TypeKindEnum::Interface &&
                                       identifier_symbol->type != expr->inferred_type;
    }
    if (expr->inferred_type && !type_is_error(expr->inferred_type) &&
        !prefer_symbol_interface_type) {
        Type const* inferred = type_resolve(expr->inferred_type);
        bool const preserve_inferred = expr->type != EXPR_INDEX && expr->type != EXPR_MEMBER &&
                                       expr->type != EXPR_CALL && expr->type != EXPR_IDENTIFIER;
        if (preserve_inferred ||
            (inferred && vj::TypeView(inferred).kind() != vj::TypeKindEnum::Any &&
             vj::TypeView(inferred).kind() != vj::TypeKindEnum::Unknown)) {
            return ir_builder_ast_type_to_ir(builder, expr->inferred_type);
        }
    }

    switch (expr->type) {
        case EXPR_COMPTIME: {
            if (expr->inferred_type && !type_is_error(expr->inferred_type)) {
                return ir_builder_ast_type_to_ir(builder, expr->inferred_type);
            }
            if (expr->as.comptime.is_block || !expr->as.comptime.expr) {
                return ir_type_create_primitive(IR_TYPE_VOID);
            }
            return ir_builder_get_expr_type(builder, expr->as.comptime.expr, symbols);
        }

        case EXPR_INTEGER:
            return ir_type_create_primitive(IR_TYPE_I64);

        case EXPR_FLOAT:
            return ir_type_create_primitive(IR_TYPE_F64);

        case EXPR_BOOL:
            return ir_type_create_primitive(IR_TYPE_I1);

        case EXPR_STRING:
        case EXPR_INTERPOLATED:
            return ir_type_create_primitive(IR_TYPE_STRING);

        case EXPR_NULL:
            return ir_type_create_pointer(ir_type_create_primitive(IR_TYPE_VOID));

        case EXPR_OBJECT:
            return ir_type_create_primitive(IR_TYPE_ANY);

        case EXPR_IDENTIFIER: {
            // Look up the symbol to get its type
            char name_buf[256];
            size_t len = expr->as.identifier.length;
            if (len >= sizeof(name_buf)) {
                len = sizeof(name_buf) - 1;
            }
            memcpy(name_buf, expr->as.identifier.name, len);
            name_buf[len] = '\0';

            const Symbol* sym = symbol_table_lookup(symbols, name_buf);
            ASTVarDecl const* var_decl =
                (sym && sym->scope_depth > 0 && !(sym->flags & SYMBOL_FLAG_IMPORTED))
                    ? ir_builder_get_symbol_variable_decl(sym)
                    : nullptr;
            if (sym) {
                IRValue const* var_ptr = ir_builder_get_symbol_value(builder, sym);
                auto const var_ptr_type_view = vj::IRValueView{var_ptr}.type();
                if (var_ptr_type_view && !var_ptr_type_view.is_pointer()) {
                    // Function parameters and other SSA locals carry the
                    // authoritative IR ABI.  In particular, an `any`
                    // parameter must remain boxed when used in interpolation
                    // or other expression contexts; the semantic symbol can
                    // still contain an older inference placeholder (often
                    // i64) from declaration analysis.
                    return var_ptr->type;
                }
                if (var_ptr_type_view.is_pointer() && var_ptr_type_view.pointee_type()) {
                    IRType* pointee =
                        const_cast<IRType*>(var_ptr_type_view.pointee_type().raw());
                    auto const pointee_type_view = var_ptr_type_view.pointee_type();
                    if ((!ir_type_is_placeholder_for_inference(pointee) ||
                         pointee_type_view.kind() == vj::IRTypeKindEnum::Any) &&
                        (!pointee_type_view.is_struct() ||
                         !pointee_type_view.struct_fields().empty())) {
                        return pointee;
                    }
                }
            }
            if (sym && sym->type) {
                Type* best_type = sym->type;
                Type* imported_type = ir_builder_try_get_imported_symbol_type(builder, sym);
                if (imported_type && type_has_struct_field_metadata(imported_type) &&
                    !type_has_struct_field_metadata(best_type)) {
                    best_type = imported_type;
                }
                IRType* best_ir_type = ir_builder_ast_type_to_ir(builder, best_type);
                auto const best_ir_type_view = vj::IRTypeView{best_ir_type};
                if (var_decl && var_decl->initializer) {
                    IRType* init_type =
                        ir_builder_get_expr_type(builder, var_decl->initializer, symbols);
                    if (init_type &&
                        (ir_type_is_placeholder_for_inference(best_ir_type) ||
                         (best_ir_type_view.is_struct() &&
                          !ir_type_has_struct_field_metadata(best_ir_type) &&
                          ir_type_has_struct_field_metadata(init_type)))) {
                        return init_type;
                    }
                }
                return best_ir_type;
            }
            if (var_decl && var_decl->initializer) {
                IRType* init_type = ir_builder_get_expr_type(builder, var_decl->initializer, symbols);
                if (init_type) {
                    return init_type;
                }
            }
            return ir_type_create_primitive(IR_TYPE_I64);
        }

        case EXPR_BINARY: {
            // For comparison operators, result is bool
            ASTTokenKind const op = expr->as.binary.op;
            if (op == ast_token_kind(TOKEN_EQUAL) || op == ast_token_kind(TOKEN_NOT_EQUAL) ||
                op == ast_token_kind(TOKEN_LESS) || op == ast_token_kind(TOKEN_LESS_EQUAL) ||
                op == ast_token_kind(TOKEN_GREATER) ||
                op == ast_token_kind(TOKEN_GREATER_EQUAL)) {
                return ir_type_create_primitive(IR_TYPE_I1);
            }
            if (op == ast_token_kind(TOKEN_QUESTION_DOT)) {
                if (expr->inferred_type) {
                    IRType* inferred = ir_builder_ast_type_to_ir(builder, expr->inferred_type);
                    if (inferred) {
                        return inferred;
                    }
                }
                return ir_type_create_primitive(IR_TYPE_ANY);
            }
            if (op == ast_token_kind(TOKEN_QUESTION_QUESTION) ||
                op == ast_token_kind(TOKEN_QUESTION_COLON)) {
                if (expr->inferred_type) {
                    IRType* inferred = ir_builder_ast_type_to_ir(builder, expr->inferred_type);
                    if (inferred) {
                        return inferred;
                    }
                }
                IRType* right_type =
                    ir_builder_get_expr_type(builder, expr->as.binary.right, symbols);
                if (right_type) {
                    return right_type;
                }
            }
            // For arithmetic/bitwise, use type of left operand
            return ir_builder_get_expr_type(builder, expr->as.binary.left, symbols);
        }

        case EXPR_UNARY: {
            ASTTokenKind const op = expr->as.unary.op;
            if (op == ast_token_kind(TOKEN_NOT)) {
                return ir_type_create_primitive(IR_TYPE_I1);
            }
            return ir_builder_get_expr_type(builder, expr->as.unary.operand, symbols);
        }

        case EXPR_TERNARY:
            // Type of ternary is type of then branch
            return ir_builder_get_expr_type(builder, expr->as.ternary.then_expr, symbols);

        case EXPR_CALL: {
            if ((ir_builder_is_identifier_named(expr->as.call.callee, "_array_get_at") ||
                 ir_builder_is_identifier_named(expr->as.call.callee, "_array_get")) &&
                expr->as.call.arg_count >= 1 && expr->as.call.arguments[0]) {
                IRType const* array_type =
                    ir_builder_get_expr_type(builder, expr->as.call.arguments[0], symbols);
                auto const array_type_view = vj::IRTypeView{array_type};
                if (array_type_view.is_array() && array_type_view.array_element_type()) {
                    return const_cast<IRType*>(array_type_view.array_element_type().raw());
                }
            }

            // Preserve a precise semantic call result before inspecting the
            // callee ABI. Promise await helpers are dynamically typed runtime
            // builtins, but the semantic checker has already recovered the
            // awaited result from the async declaration contract. V8 carries
            // this continuation value type into representation selection;
            // returning Any here would erase it before the mid-tier graph is
            // built. Only an actually unresolved dynamic call stays tagged.
            Type* semantic_call_type = ir_builder_get_semantic_expr_type(builder, expr, symbols);
            if (semantic_call_type &&
                vj::TypeView(type_resolve(semantic_call_type)).kind() !=
                    vj::TypeKindEnum::Any) {
                return ir_builder_ast_type_to_ir(builder, semantic_call_type);
            }

            // Calling a dynamically typed value returns tagged Any. An absent
            // call-result inference must not fall through to the legacy I64
            // default and reinterpret floating/string results as integers.
            Type* dynamic_callee_type = ir_builder_get_semantic_expr_type(
                builder, expr->as.call.callee, symbols);
            if (dynamic_callee_type &&
                vj::TypeView(type_resolve(dynamic_callee_type)).kind() == vj::TypeKindEnum::Any) {
                return ir_type_create_primitive(IR_TYPE_ANY);
            }
            if (semantic_call_type) {
                return ir_builder_ast_type_to_ir(builder, semantic_call_type);
            }

            // Fallback: get return type of called function
            if (expr->as.call.callee && expr->as.call.callee->type == EXPR_IDENTIFIER) {
                char name_buf[256];
                size_t len = expr->as.call.callee->as.identifier.length;
                if (len >= sizeof(name_buf)) {
                    len = sizeof(name_buf) - 1;
                }
                memcpy(name_buf, expr->as.call.callee->as.identifier.name, len);
                name_buf[len] = '\0';

                const Symbol* sym = symbol_table_lookup(symbols, name_buf);
                const TypeFunction* symbol_function =
                    sym && sym->type ? vj::TypeView(sym->type).as_function() : nullptr;
                if (symbol_function) {
                    return ir_builder_ast_type_to_ir(builder, symbol_function->return_type);
                }
                ASTVarDecl const* var_decl =
                    (sym && sym->scope_depth > 0 && !(sym->flags & SYMBOL_FLAG_IMPORTED))
                        ? ir_builder_get_symbol_variable_decl(sym)
                        : nullptr;
                if (var_decl && var_decl->initializer && var_decl->initializer->type == EXPR_LAMBDA) {
                    IRType const* lambda_type =
                        ir_builder_get_expr_type(builder, var_decl->initializer, symbols);
                    auto const lambda_type_view = vj::IRTypeView{lambda_type};
                    if (lambda_type_view.is_function() && lambda_type_view.function_return_type()) {
                        return const_cast<IRType*>(lambda_type_view.function_return_type().raw());
                    }
                }
            }
            return ir_type_create_primitive(IR_TYPE_I64);
        }

        case EXPR_LAMBDA: {
            ASTLambdaExpr const* lambda = &expr->as.lambda;
            if (lambda->inferred_type && type_is_function(lambda->inferred_type)) {
                return ir_builder_ast_type_to_ir(builder, lambda->inferred_type);
            }

            IRType* return_type = nullptr;
            if (lambda->is_expression && lambda->body_expr) {
                return_type = ir_builder_get_expr_type(builder, lambda->body_expr, symbols);
            }
            if (!return_type) {
                return_type = ir_type_create_primitive(IR_TYPE_VOID);
            }

            IRType** param_types = nullptr;
            if (lambda->param_count > 0) {
                param_types = static_cast<IRType**>(
                    vj_heap_alloc(lambda->param_count * sizeof(IRType*)));
                for (size_t i = 0; i < lambda->param_count; i++) {
                    ASTParam const* param = &lambda->params[i];
                    if (param->type_name && param->type_name_length > 0) {
                        param_types[i] = ir_builder_resolve_type_name(
                            builder, param->type_name, param->type_name_length);
                    } else {
                        param_types[i] = ir_type_create_primitive(IR_TYPE_I64);
                    }
                }
            }

            return ir_type_create_function_ex(return_type, param_types, lambda->param_count,
                                              ir_builder_lambda_is_variadic(lambda));
        }

        case EXPR_INDEX: {
            // Tuples use boxed array storage, but a constant index still has
            // a precise element type. Preserve that type for native calls
            // (for example, printing tuple[1] as a string rather than as raw
            // boxed bits).
            ASTExpr const* tuple_expr = expr->as.index.array;
            if (tuple_expr && tuple_expr->type == EXPR_IDENTIFIER) {
                const Symbol* tuple_symbol = symbol_table_lookup(
                    symbols, tuple_expr->as.identifier.name);
                ASTVarDecl const* tuple_decl =
                    tuple_symbol ? ir_builder_get_symbol_variable_decl(tuple_symbol) : nullptr;
                if (tuple_decl) {
                    tuple_expr = tuple_decl->initializer;
                }
            }
            if (tuple_expr && tuple_expr->type == EXPR_TUPLE &&
                expr->as.index.index && expr->as.index.index->type == EXPR_INTEGER) {
                long long const index = expr->as.index.index->as.integer_lit.value;
                if (index >= 0 && (size_t)index < tuple_expr->as.array.count) {
                    return ir_builder_get_expr_type(
                        builder, tuple_expr->as.array.elements[(size_t)index], symbols);
                }
            }

            // Get element type of array
            IRType const* arr_type =
                ir_builder_get_expr_type(builder, expr->as.index.array, symbols);
            auto const arr_type_view = vj::IRTypeView{arr_type};
            if (arr_type_view.is_array() && arr_type_view.array_element_type()) {
                return const_cast<IRType*>(arr_type_view.array_element_type().raw());
            }
            if (arr_type_view && arr_type_view.kind() == vj::IRTypeKindEnum::Any) {
                return ir_type_create_primitive(IR_TYPE_ANY);
            }
            if (arr_type_view && arr_type_view.kind() == vj::IRTypeKindEnum::String) {
                return ir_type_create_primitive(IR_TYPE_I8);
            }
            return ir_type_create_primitive(IR_TYPE_I64);
        }

        case EXPR_MEMBER: {
            if (expr->as.member.object && expr->as.member.object->type == EXPR_IDENTIFIER) {
                char ns_name[256];
                size_t const ns_len =
                    expr->as.member.object->as.identifier.length < sizeof(ns_name) - 1
                        ? expr->as.member.object->as.identifier.length
                        : sizeof(ns_name) - 1;
                memcpy(ns_name, expr->as.member.object->as.identifier.name, ns_len);
                ns_name[ns_len] = '\0';

                const Symbol* ns_sym = symbol_table_lookup(symbols, ns_name);
                VJModule* module = ir_resolve_module_symbol_module(builder, ns_sym);
                char qualified_name[512];
                int const written =
                    snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", ns_name,
                             (int)expr->as.member.member_length, expr->as.member.member);
                if (!module && written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol const* qualified_sym = symbol_table_lookup(symbols, qualified_name);
                    if (qualified_sym && qualified_sym->type && type_is_function(qualified_sym->type)) {
                        return ir_builder_ast_type_to_ir(builder, qualified_sym->type);
                    }
                }

                if (module) {
                    for (size_t i = 0; i < module->symbol_count; i++) {
                        VJModuleSymbol const* mod_sym = &module->symbols[i];
                        if (mod_sym->name_length == expr->as.member.member_length &&
                            strncmp(mod_sym->name, expr->as.member.member,
                                    expr->as.member.member_length) == 0) {
                            if (mod_sym->is_function && mod_sym->declaration &&
                                mod_sym->declaration->type == DECL_FUNCTION) {
                                ASTFuncDecl const* func_decl = &mod_sym->declaration->as.func;
                                if (func_decl->return_type_expr) {
                                    IRType* resolved_return =
                                        ir_builder_resolve_type_expr(builder, func_decl->return_type_expr);
                                    if (resolved_return) {
                                        return ir_type_create_function_ex(resolved_return, nullptr,
                                                                          func_decl->param_count,
                                                                          func_decl->is_variadic);
                                    }
                                } else if (func_decl->return_type && func_decl->return_type_length > 0) {
                                    IRType* resolved_return = ir_builder_resolve_type_name(
                                        builder, func_decl->return_type, func_decl->return_type_length);
                                    if (resolved_return) {
                                        return ir_type_create_function_ex(resolved_return, nullptr,
                                                                          func_decl->param_count,
                                                                          func_decl->is_variadic);
                                    }
                                }
                            }
                            if (mod_sym->is_variable && mod_sym->declaration &&
                                mod_sym->declaration->type == DECL_VARIABLE) {
                                ASTVarDecl const* var_decl = &mod_sym->declaration->as.var;
                                if (var_decl->type_expr) {
                                    IRType* resolved_type =
                                        ir_builder_resolve_type_expr(builder, var_decl->type_expr);
                                    if (resolved_type) {
                                        return resolved_type;
                                    }
                                } else if (var_decl->type_name && var_decl->type_name_length > 0) {
                                    IRType* resolved_type = ir_builder_resolve_type_name(
                                        builder, var_decl->type_name, var_decl->type_name_length);
                                    if (resolved_type) {
                                        return resolved_type;
                                    }
                                }
                            }
                        }
                    }

                    if (SymbolTable* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module)) {
                        char member_name_buf[256];
                        size_t const member_name_len =
                            expr->as.member.member_length < sizeof(member_name_buf) - 1
                                ? expr->as.member.member_length
                                : sizeof(member_name_buf) - 1;
                        memcpy(member_name_buf, expr->as.member.member, member_name_len);
                        member_name_buf[member_name_len] = '\0';

                        const Symbol* member_sym = symbol_table_lookup(module_symbols, member_name_buf);
                        if (member_sym && member_sym->kind == SYMBOL_FUNCTION) {
                            ASTDecl* chained_decl =
                                ir_resolve_imported_function_decl(member_sym, module);
                            if (chained_decl && chained_decl->type == DECL_FUNCTION) {
                                Symbol imported_view = ir_make_imported_function_symbol_view(
                                    member_sym, module->resolved_path);
                                IRType* fn_type = ir_builder_make_function_type_from_decl(
                                    builder, chained_decl, module_symbols, &imported_view);
                                if (fn_type) {
                                    return fn_type;
                                }
                            }
                        }
                        if (member_sym && member_sym->type) {
                            return ir_builder_ast_type_to_ir(builder, member_sym->type);
                        }
                    }
                } else if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol const* qualified_sym = symbol_table_lookup(symbols, qualified_name);
                    if (qualified_sym && qualified_sym->type && type_is_function(qualified_sym->type)) {
                        return ir_builder_ast_type_to_ir(builder, qualified_sym->type);
                    }
                }
            }

            VJModule* imported_member_module = nullptr;
            const Symbol* imported_type_member = ir_resolve_imported_type_member_symbol(
                builder, &expr->as.member, symbols, &imported_member_module);
            if (imported_type_member) {
                if (imported_type_member->type) {
                    return ir_builder_ast_type_to_ir(builder, imported_type_member->type);
                }
                if (imported_type_member->kind == SYMBOL_FUNCTION && imported_member_module) {
                    ASTDecl* chained_decl =
                        ir_resolve_imported_function_decl(imported_type_member,
                                                          imported_member_module);
                    if (chained_decl && chained_decl->type == DECL_FUNCTION) {
                        Symbol imported_view = ir_make_imported_function_symbol_view(
                            imported_type_member, imported_member_module->resolved_path);
                        IRType* fn_type = ir_builder_make_function_type_from_decl(
                            builder, chained_decl,
                            ir_module_semantic_symbols_for_lookup(builder, imported_member_module),
                            &imported_view);
                        if (fn_type) {
                            return fn_type;
                        }
                    }
                }
            }

            // Get field type from struct
            IRType const* obj_type =
                ir_builder_get_expr_type(builder, expr->as.member.object, symbols);
            auto const obj_type_view = vj::IRTypeView{obj_type};
            if (obj_type_view.is_struct()) {
                auto const field_names = obj_type_view.struct_field_names();
                auto const field_types = obj_type_view.struct_fields();
                for (size_t i = 0; i < field_names.size() && i < field_types.size(); i++) {
                    if (field_names[i]) {
                        if (strlen(field_names[i]) ==
                                expr->as.member.member_length &&
                            strncmp(field_names[i], expr->as.member.member,
                                    expr->as.member.member_length) == 0) {
                            return field_types[i];
                        }
                    }
                }
            }
            Type* obj_sem_type =
                ir_builder_get_semantic_expr_type(builder, expr->as.member.object, symbols);
            Type const* resolved_obj_sem_type = type_resolve(obj_sem_type);
            const bool resolved_obj_is_struct =
                resolved_obj_sem_type &&
                vj::TypeView(resolved_obj_sem_type).kind() == vj::TypeKindEnum::Struct;
            const auto resolved_obj_name =
                resolved_obj_is_struct ? vj::TypeView(resolved_obj_sem_type).name()
                                       : std::string_view{};
            if (!resolved_obj_name.empty()) {
                char qualified_method_name[512];
                int const written =
                    snprintf(qualified_method_name, sizeof(qualified_method_name), "%s::%.*s",
                             resolved_obj_name.data(),
                             (int)expr->as.member.member_length, expr->as.member.member);
                if (written > 0 && (size_t)written < sizeof(qualified_method_name)) {
                    Symbol const* method_sym = symbol_table_lookup(symbols, qualified_method_name);
                    if (method_sym && method_sym->kind == SYMBOL_FUNCTION && method_sym->type &&
                        type_is_function(method_sym->type)) {
                        return ir_builder_ast_type_to_ir(builder, method_sym->type);
                    }
                }
            }
            if ((obj_type_view && obj_type_view.kind() == vj::IRTypeKindEnum::Any) ||
                (resolved_obj_sem_type &&
                 (vj::TypeView(resolved_obj_sem_type).kind() == vj::TypeKindEnum::Any ||
                  vj::TypeView(resolved_obj_sem_type).kind() == vj::TypeKindEnum::Object))) {
                return ir_type_create_primitive(IR_TYPE_ANY);
            }
            const auto resolved_obj_fields =
                resolved_obj_is_struct ? vj::TypeView(resolved_obj_sem_type).struct_fields()
                                       : std::span<const TypeField>{};
            if (!resolved_obj_fields.empty()) {
                for (const TypeField& f : resolved_obj_fields) {
                    if (f.name && f.name_length == expr->as.member.member_length &&
                        strncmp(f.name, expr->as.member.member, expr->as.member.member_length) == 0) {
                        return f.type ? ir_builder_ast_type_to_ir(builder, f.type)
                                       : ir_type_create_primitive(IR_TYPE_I64);
                    }
                }
            }
            return ir_type_create_primitive(IR_TYPE_I64);
        }

        case EXPR_SCOPE_ACCESS: {
            if (expr->as.scope.object && expr->as.scope.object->type == EXPR_IDENTIFIER) {
                char ns_name[256];
                size_t const ns_len =
                    expr->as.scope.object->as.identifier.length < sizeof(ns_name) - 1
                        ? expr->as.scope.object->as.identifier.length
                        : sizeof(ns_name) - 1;
                memcpy(ns_name, expr->as.scope.object->as.identifier.name, ns_len);
                ns_name[ns_len] = '\0';

                const Symbol* ns_sym = symbol_table_lookup(symbols, ns_name);
                VJModule const* module = ir_resolve_module_symbol_module(builder, ns_sym);
                char qualified_name[512];
                int const written =
                    snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", ns_name,
                             (int)expr->as.scope.name_length, expr->as.scope.name);
                if (!module && written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol const* qualified_sym = symbol_table_lookup(symbols, qualified_name);
                    if (qualified_sym && qualified_sym->type) {
                        return ir_builder_ast_type_to_ir(builder, qualified_sym->type);
                    }
                }

                if (SymbolTable const* module_symbols =
                        ir_module_semantic_symbols_for_lookup(builder, module)) {
                    char member_name_buf[256];
                    size_t const member_name_len =
                        expr->as.scope.name_length < sizeof(member_name_buf) - 1
                            ? expr->as.scope.name_length
                            : sizeof(member_name_buf) - 1;
                    memcpy(member_name_buf, expr->as.scope.name, member_name_len);
                    member_name_buf[member_name_len] = '\0';

                    Symbol const* member_sym = symbol_table_lookup(module_symbols, member_name_buf);
                    if (member_sym && member_sym->type) {
                        return ir_builder_ast_type_to_ir(builder, member_sym->type);
                    }
                } else if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol const* qualified_sym = symbol_table_lookup(symbols, qualified_name);
                    if (qualified_sym && qualified_sym->type) {
                        return ir_builder_ast_type_to_ir(builder, qualified_sym->type);
                    }
                }
            }

            if (expr->as.scope.object && expr->as.scope.object->type == EXPR_SCOPE_ACCESS) {
                ASTScopeExpr const* parent_scope = &expr->as.scope.object->as.scope;
                if (parent_scope->object && parent_scope->object->type == EXPR_IDENTIFIER) {
                    char module_alias[256];
                    size_t const alias_len =
                        parent_scope->object->as.identifier.length < sizeof(module_alias) - 1
                            ? parent_scope->object->as.identifier.length
                            : sizeof(module_alias) - 1;
                    memcpy(module_alias, parent_scope->object->as.identifier.name, alias_len);
                    module_alias[alias_len] = '\0';

                    const Symbol* module_sym = symbol_table_lookup(symbols, module_alias);
                    VJModule* module = ir_resolve_module_symbol_module(builder, module_sym);
                    if (SymbolTable* module_symbols = ir_module_semantic_symbols_for_lookup(builder, module)) {
                        char qualified_name[512];
                        int const written =
                            snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                                     (int)parent_scope->name_length, parent_scope->name,
                                     (int)expr->as.scope.name_length, expr->as.scope.name);
                        if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                            const Symbol* chained_sym = symbol_table_lookup(module_symbols, qualified_name);
                            if (chained_sym) {
                                if (chained_sym->type) {
                                    return ir_builder_ast_type_to_ir(builder, chained_sym->type);
                                }
                                if (chained_sym->kind == SYMBOL_FUNCTION) {
                                    ASTDecl* chained_decl =
                                        ir_resolve_imported_function_decl(chained_sym, module);
                                    if (chained_decl && chained_decl->type == DECL_FUNCTION) {
                                        Symbol imported_view = ir_make_imported_function_symbol_view(
                                            chained_sym, module->resolved_path);
                                        IRType* fn_type = ir_builder_make_function_type_from_decl(
                                            builder, chained_decl, module_symbols,
                                            &imported_view);
                                        if (fn_type) {
                                            return fn_type;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            return ir_type_create_primitive(IR_TYPE_I64);
        }

        case EXPR_ARRAY:
        case EXPR_TUPLE:
            // Infer the storage type from every element. Looking only at the
            // first element makes a heterogeneous array appear homogeneous to
            // later index expressions and causes native reads to unbox with
            // the wrong type.
            if (expr->as.array.count > 0 && expr->as.array.elements[0]) {
                IRType* elem_type =
                    ir_builder_get_expr_type(builder, expr->as.array.elements[0], symbols);
                bool heterogeneous = false;
                for (size_t i = 1; i < expr->as.array.count; i++) {
                    ASTExpr* element = expr->as.array.elements[i];
                    IRType const* element_type =
                        element ? ir_builder_get_expr_type(builder, element, symbols) : nullptr;
                    if (!element_type || !elem_type ||
                        vj::IRTypeView{element_type}.kind() != vj::IRTypeView{elem_type}.kind()) {
                        heterogeneous = true;
                        break;
                    }
                }
                if (heterogeneous) {
                    elem_type = ir_type_create_primitive(IR_TYPE_ANY);
                }
                return ir_type_create_array(elem_type, expr->as.array.count);
            }
            return ir_type_create_array(ir_type_create_primitive(IR_TYPE_I64), 0);

        case EXPR_ASSIGNMENT:
            return ir_builder_get_expr_type(builder, expr->as.assign.value, symbols);

        case EXPR_STRUCT: {
            // Return the proper struct IR type so that variables initialized
            // with struct literals (e.g. inside function bodies) get a correctly
            // typed alloca and field accesses resolve to the right index.
            ASTStructLit const* lit = &expr->as.struct_lit;
            if (lit->type_name && lit->type_name_length > 0) {
                char slit_name_buf[256];
                size_t const slit_len = lit->type_name_length < sizeof(slit_name_buf) - 1
                                            ? lit->type_name_length
                                            : sizeof(slit_name_buf) - 1;
                memcpy(slit_name_buf, lit->type_name, slit_len);
                slit_name_buf[slit_len] = '\0';
                Type* struct_type = ir_builder_resolve_semantic_type_name(
                    builder, symbols, slit_name_buf, slit_len);
                Type* resolved_struct = type_resolve(struct_type);
                if (resolved_struct && vj::TypeView(resolved_struct).as_struct()) {
                    return ir_builder_ast_type_to_ir(builder, resolved_struct);
                }
            }
            return ir_type_create_primitive(IR_TYPE_I64);
        }

        default:
            return ir_type_create_primitive(IR_TYPE_I64);
    }
}

static Type* ir_builder_get_semantic_expr_type(IRBuilder* builder, ASTExpr* expr,
                                               SymbolTable* symbols) {
    IRSemanticTypeProfileScope query_profile;
    if (!expr || !symbols) {
        return nullptr;
    }

    if (expr->inferred_type && !type_is_error(expr->inferred_type)) {
        Type const* inferred = type_resolve(expr->inferred_type);
        if ((expr->type != EXPR_INDEX && expr->type != EXPR_MEMBER &&
             expr->type != EXPR_IDENTIFIER) ||
            (inferred && vj::TypeView(inferred).kind() != vj::TypeKindEnum::Any &&
             vj::TypeView(inferred).kind() != vj::TypeKindEnum::Unknown)) {
            return expr->inferred_type;
        }
    }

    switch (expr->type) {
        case EXPR_IDENTIFIER: {
            char name_buf[256];
            size_t const len = expr->as.identifier.length < sizeof(name_buf) - 1
                                   ? expr->as.identifier.length
                                   : sizeof(name_buf) - 1;
            memcpy(name_buf, expr->as.identifier.name, len);
            name_buf[len] = '\0';

            const Symbol* sym = symbol_table_lookup(symbols, name_buf);
            if (sym && sym->type) {
                Type* best_type = sym->type;
                Type* imported_type = ir_builder_try_get_imported_symbol_type(builder, sym);
                if (imported_type && type_has_struct_field_metadata(imported_type) &&
                    !type_has_struct_field_metadata(best_type)) {
                    best_type = imported_type;
                }

                ASTVarDecl const* var_decl =
                    (sym->scope_depth > 0 && !(sym->flags & SYMBOL_FLAG_IMPORTED))
                        ? ir_builder_get_symbol_variable_decl(sym)
                        : nullptr;
                if (var_decl) {
                    Type* declared_type = nullptr;
                    if (var_decl->type_expr &&
                        var_decl->type_expr->kind == AST_TYPE_NAMED) {
                        declared_type = ir_builder_resolve_semantic_type_name(
                            builder, symbols, var_decl->type_expr->as.named.name,
                            var_decl->type_expr->as.named.length);
                    } else if (var_decl->type_expr &&
                               var_decl->type_expr->kind == AST_TYPE_APPLIED &&
                               var_decl->type_expr->as.applied.base &&
                               var_decl->type_expr->as.applied.base->kind == AST_TYPE_NAMED) {
                        declared_type = ir_builder_resolve_semantic_type_name(
                            builder, symbols, var_decl->type_expr->as.applied.base->as.named.name,
                            var_decl->type_expr->as.applied.base->as.named.length);
                    } else if (var_decl->type_name && var_decl->type_name_length > 0) {
                        declared_type = ir_builder_resolve_semantic_type_name(
                            builder, symbols, var_decl->type_name,
                            var_decl->type_name_length);
                    }
                    Type const* resolved_declared_type = type_resolve(declared_type);
                    if (resolved_declared_type &&
                        vj::TypeView(resolved_declared_type).kind() != vj::TypeKindEnum::Any &&
                        vj::TypeView(resolved_declared_type).kind() !=
                            vj::TypeKindEnum::Unknown) {
                        return declared_type;
                    }
                }
                if (var_decl && var_decl->initializer) {
                    Type* init_type =
                        ir_builder_get_semantic_expr_type(builder, var_decl->initializer, symbols);
                    if (init_type &&
                        (type_is_placeholder_for_inference(best_type) ||
                         (type_has_struct_field_metadata(init_type) &&
                          !type_has_struct_field_metadata(best_type)))) {
                        return init_type;
                    }
                }

                Type const* resolved = type_resolve(best_type);
                if (type_has_struct_field_metadata(best_type) ||
                    (resolved && vj::TypeView(resolved).kind() != vj::TypeKindEnum::Struct &&
                     vj::TypeView(resolved).kind() != vj::TypeKindEnum::Alias)) {
                    return best_type;
                }
            }
            ASTVarDecl const* var_decl =
                (sym && sym->scope_depth > 0 && !(sym->flags & SYMBOL_FLAG_IMPORTED))
                    ? ir_builder_get_symbol_variable_decl(sym)
                    : nullptr;
            if (var_decl && var_decl->initializer) {
                return ir_builder_get_semantic_expr_type(builder, var_decl->initializer, symbols);
            }
            return nullptr;
        }

        case EXPR_STRUCT: {
            ASTStructLit const* lit = &expr->as.struct_lit;
            if (!lit->type_name || lit->type_name_length == 0) {
                return nullptr;
            }

            char type_name_buf[256];
            size_t const len = lit->type_name_length < sizeof(type_name_buf) - 1
                                   ? lit->type_name_length
                                   : sizeof(type_name_buf) - 1;
            memcpy(type_name_buf, lit->type_name, len);
            type_name_buf[len] = '\0';

            Symbol const* sym = symbol_table_lookup(symbols, type_name_buf);
            return sym ? sym->type : nullptr;
        }

        case EXPR_MEMBER: {
            if (expr->as.member.object && expr->as.member.object->type == EXPR_IDENTIFIER) {
                char ns_name[256];
                size_t const ns_len =
                    expr->as.member.object->as.identifier.length < sizeof(ns_name) - 1
                        ? expr->as.member.object->as.identifier.length
                        : sizeof(ns_name) - 1;
                memcpy(ns_name, expr->as.member.object->as.identifier.name, ns_len);
                ns_name[ns_len] = '\0';

                char qualified_name[512];
                int const written =
                    snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", ns_name,
                             (int)expr->as.member.member_length, expr->as.member.member);
                if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol const* qualified_sym = symbol_table_lookup(symbols, qualified_name);
                    if (qualified_sym && qualified_sym->type) {
                        return qualified_sym->type;
                    }
                }

                const Symbol* ns_sym = symbol_table_lookup(symbols, ns_name);
                VJModule const* module = ir_resolve_module_symbol_module(builder, ns_sym);
                if (module) {
                    if (SymbolTable const* module_symbols =
                            ir_module_semantic_symbols_for_lookup(builder, module)) {
                        char member_name_buf[256];
                        size_t const member_name_len =
                            expr->as.member.member_length < sizeof(member_name_buf) - 1
                                ? expr->as.member.member_length
                                : sizeof(member_name_buf) - 1;
                        memcpy(member_name_buf, expr->as.member.member, member_name_len);
                        member_name_buf[member_name_len] = '\0';

                        Symbol const* member_sym =
                            symbol_table_lookup(module_symbols, member_name_buf);
                        if (member_sym && member_sym->type) {
                            return member_sym->type;
                        }
                    }
                    for (size_t i = 0; i < module->symbol_count; i++) {
                        VJModuleSymbol const* mod_sym = &module->symbols[i];
                        if (mod_sym->name_length == expr->as.member.member_length &&
                            strncmp(mod_sym->name, expr->as.member.member,
                                    expr->as.member.member_length) == 0 &&
                            mod_sym->is_variable && mod_sym->declaration &&
                            mod_sym->declaration->type == DECL_VARIABLE) {
                            ASTVarDecl const* var_decl = &mod_sym->declaration->as.var;
                            if (var_decl->type_name && var_decl->type_name_length > 0) {
                                return ir_builder_resolve_semantic_type_name(
                                    builder, symbols, var_decl->type_name, var_decl->type_name_length);
                            }
                        }
                    }
                }
            }

            VJModule* imported_member_module = nullptr;
            const Symbol* imported_type_member = ir_resolve_imported_type_member_symbol(
                builder, &expr->as.member, symbols, &imported_member_module);
            if (imported_type_member) {
                if (imported_type_member->type) {
                    return imported_type_member->type;
                }
                Type* imported_type = ir_builder_try_get_imported_symbol_type(builder,
                                                                              imported_type_member);
                if (imported_type) {
                    return imported_type;
                }
                (void)imported_member_module;
            }

            Type const* obj_type =
                ir_builder_get_semantic_expr_type(builder, expr->as.member.object, symbols);
            const auto obj_fields =
                obj_type && vj::TypeView(obj_type).kind() == vj::TypeKindEnum::Struct
                    ? vj::TypeView(obj_type).struct_fields()
                    : std::span<const TypeField>{};
            if (obj_fields.empty()) {
                return nullptr;
            }

            for (const TypeField& f : obj_fields) {
                if (f.name && f.name_length == expr->as.member.member_length &&
                    strncmp(f.name, expr->as.member.member, expr->as.member.member_length) == 0) {
                    return f.type;
                }
            }

            // Impl methods are stored as qualified symbols rather than struct fields.
            // Resolve them here so native call lowering does not fall through to its
            // scalar fallback type when the method is generic.
            const char* owner_name = type_struct_name(obj_type);
            if (owner_name && symbols) {
                char method_name[512];
                int const written =
                    snprintf(method_name, sizeof(method_name), "%s::%.*s", owner_name,
                             (int)expr->as.member.member_length, expr->as.member.member);
                if (written > 0 && (size_t)written < sizeof(method_name)) {
                    Symbol const* method_sym = symbol_table_lookup(symbols, method_name);
                    if (method_sym && method_sym->type &&
                        vj::TypeView(type_resolve(method_sym->type)).as_function()) {
                        return method_sym->type;
                    }
                }
            }
            return nullptr;
        }

        case EXPR_SCOPE_ACCESS: {
            if (expr->as.scope.object && expr->as.scope.object->type == EXPR_IDENTIFIER) {
                char ns_name[256];
                size_t const ns_len =
                    expr->as.scope.object->as.identifier.length < sizeof(ns_name) - 1
                        ? expr->as.scope.object->as.identifier.length
                        : sizeof(ns_name) - 1;
                memcpy(ns_name, expr->as.scope.object->as.identifier.name, ns_len);
                ns_name[ns_len] = '\0';

                char qualified_name[512];
                int const written =
                    snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", ns_name,
                             (int)expr->as.scope.name_length, expr->as.scope.name);
                if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol const* qualified_sym = symbol_table_lookup(symbols, qualified_name);
                    if (qualified_sym && qualified_sym->type) {
                        return qualified_sym->type;
                    }
                }

                const Symbol* ns_sym = symbol_table_lookup(symbols, ns_name);
                VJModule const* module = ir_resolve_module_symbol_module(builder, ns_sym);
                if (SymbolTable const* module_symbols =
                        ir_module_semantic_symbols_for_lookup(builder, module)) {
                    char member_name_buf[256];
                    size_t const member_name_len =
                        expr->as.scope.name_length < sizeof(member_name_buf) - 1
                            ? expr->as.scope.name_length
                            : sizeof(member_name_buf) - 1;
                    memcpy(member_name_buf, expr->as.scope.name, member_name_len);
                    member_name_buf[member_name_len] = '\0';

                    Symbol const* member_sym = symbol_table_lookup(module_symbols, member_name_buf);
                    if (member_sym && member_sym->type) {
                        return member_sym->type;
                    }
                }
            }

            return nullptr;
        }

        case EXPR_CALL: {
            Type* specialized_call_type =
                ir_builder_specialize_builtin_call_type(builder, expr, symbols);
            if (specialized_call_type) {
                return specialized_call_type;
            }

            if (expr->as.call.callee && expr->as.call.callee->type == EXPR_MEMBER) {
                ASTMemberExpr const* member = &expr->as.call.callee->as.member;
                Type* object_type = ir_builder_get_semantic_expr_type(
                    builder, member->object, symbols);
                Type const* resolved_object_type = type_resolve(object_type);
                const auto interface_methods =
                    resolved_object_type &&
                            vj::TypeView(resolved_object_type).kind() ==
                                vj::TypeKindEnum::Interface
                        ? vj::TypeView(resolved_object_type).interface_methods()
                        : std::span<const TypeInterfaceMethod>{};
                if (!interface_methods.empty()) {
                    for (const TypeInterfaceMethod& method : interface_methods) {
                        if (method.name_length == member->member_length &&
                            strncmp(method.name, member->member,
                                    member->member_length) == 0) {
                            return method.return_type;
                        }
                    }
                }
            }

            Type const* callee_type = nullptr;
            if (expr->as.call.callee) {
                callee_type =
                    ir_builder_get_semantic_expr_type(builder, expr->as.call.callee, symbols);
            }
            const TypeFunction* callee_function =
                callee_type ? vj::TypeView(callee_type).as_function() : nullptr;
            if (!callee_function) {
                return nullptr;
            }
            return callee_function->return_type;
        }

        case EXPR_CAST: {
            // Deferred semantic analysis does not annotate every cast
            // expression before the lazy IR transaction begins.  Recover the
            // target type from the AST using the same resolver as cast
            // lowering; otherwise a member access such as
            // `(value as PublicDetailLookupResult).statusCode` loses its
            // struct fields even though the explicit target is fully known.
            if (expr->as.cast.target_type) {
                Type* target = ir_builder_resolve_semantic_type_expr(
                    builder, symbols, expr->as.cast.target_type);
                if (target && !type_is_error(target)) {
                    return target;
                }
            }
            return expr->as.cast.operand
                       ? ir_builder_get_semantic_expr_type(
                             builder, expr->as.cast.operand, symbols)
                       : nullptr;
        }

        case EXPR_LAMBDA:
            return expr->as.lambda.inferred_type;

        case EXPR_INDEX: {
            ASTExpr const* tuple_expr = expr->as.index.array;
            if (tuple_expr && tuple_expr->type == EXPR_IDENTIFIER) {
                char tuple_name[256];
                size_t const tuple_name_length =
                    tuple_expr->as.identifier.length < sizeof(tuple_name) - 1
                        ? tuple_expr->as.identifier.length
                        : sizeof(tuple_name) - 1;
                memcpy(tuple_name, tuple_expr->as.identifier.name, tuple_name_length);
                tuple_name[tuple_name_length] = '\0';
                const Symbol* tuple_symbol = symbol_table_lookup(symbols, tuple_name);
                ASTVarDecl const* tuple_decl =
                    tuple_symbol ? ir_builder_get_symbol_variable_decl(tuple_symbol) : nullptr;
                if (tuple_decl) {
                    tuple_expr = tuple_decl->initializer;
                    if (!tuple_decl->is_mutable && tuple_expr &&
                        tuple_expr->type == EXPR_ARRAY && expr->as.index.index &&
                        expr->as.index.index->type == EXPR_INTEGER) {
                        int64_t const index = expr->as.index.index->as.integer_lit.value;
                        if (index >= 0 && (size_t)index < tuple_expr->as.array.count) {
                            Type* concrete = ir_builder_get_semantic_expr_type(
                                builder, tuple_expr->as.array.elements[index], symbols);
                            if (concrete &&
                                vj::TypeView(type_resolve(concrete)).kind() ==
                                    vj::TypeKindEnum::Struct) {
                                return concrete;
                            }
                        }
                    }
                }
            }
            if (tuple_expr && tuple_expr->type == EXPR_TUPLE &&
                expr->as.index.index && expr->as.index.index->type == EXPR_INTEGER) {
                long long const index = expr->as.index.index->as.integer_lit.value;
                if (index >= 0 && (size_t)index < tuple_expr->as.array.count) {
                    return ir_builder_get_semantic_expr_type(
                        builder, tuple_expr->as.array.elements[(size_t)index], symbols);
                }
            }

            Type* arr_type =
                ir_builder_get_semantic_expr_type(builder, expr->as.index.array, symbols);
            Type const* resolved_arr_type = type_resolve(arr_type);
            const TypeArray* array_info =
                resolved_arr_type ? vj::TypeView(resolved_arr_type).as_array() : nullptr;
            if (array_info) {
                return array_info->element_type;
            }
            return expr->inferred_type && !type_is_error(expr->inferred_type)
                       ? expr->inferred_type
                       : nullptr;
        }

        default:
            return nullptr;
    }
}

// ============================================================================
// Utility Functions
// ============================================================================

static IROpcode get_binop_opcode(ASTTokenKind op) {
    switch (op) {
        case ast_token_kind(TOKEN_PLUS):
            return IR_ADD;
        case ast_token_kind(TOKEN_MINUS):
            return IR_SUB;
        case ast_token_kind(TOKEN_STAR):
            return IR_MUL;
        case ast_token_kind(TOKEN_SLASH):
            return IR_DIV;
        case ast_token_kind(TOKEN_MODULO):
            return IR_MOD;
        case ast_token_kind(TOKEN_BIT_AND):
            return IR_AND;
        case ast_token_kind(TOKEN_BIT_OR):
            return IR_OR;
        case ast_token_kind(TOKEN_BIT_XOR):
            return IR_XOR;
        case ast_token_kind(TOKEN_LEFT_SHIFT):
            return IR_SHL;
        case ast_token_kind(TOKEN_RIGHT_SHIFT):
            return IR_SAR;
        default:
            return IR_NOP;
    }
}

static IROpcode get_cmp_opcode(ASTTokenKind op) {
    switch (op) {
        case ast_token_kind(TOKEN_EQUAL):
            return IR_CMP_EQ;
        case ast_token_kind(TOKEN_NOT_EQUAL):
            return IR_CMP_NE;
        case ast_token_kind(TOKEN_LESS):
            return IR_CMP_LT;
        case ast_token_kind(TOKEN_GREATER):
            return IR_CMP_GT;
        case ast_token_kind(TOKEN_LESS_EQUAL):
            return IR_CMP_LE;
        case ast_token_kind(TOKEN_GREATER_EQUAL):
            return IR_CMP_GE;
        default:
            return IR_NOP;
    }
}

static IROpcode get_unary_opcode(ASTTokenKind op) {
    switch (op) {
        case ast_token_kind(TOKEN_MINUS):
            return IR_NEG;
        case ast_token_kind(TOKEN_NOT):
            return IR_LOG_NOT;
        case ast_token_kind(TOKEN_BIT_NOT):
            return IR_NOT;
        default:
            return IR_NOP;
    }
}

// ============================================================================
// Symbol Management
// ============================================================================

static void ir_builder_set_symbol_value(IRBuilder* builder, const Symbol* symbol, IRValue* value) {
    // Always append — never update in-place.
    // This mirrors the always-append semantics of ir_builder_set_local_var and
    // makes the watermark scope stack work for symbol_map too: entries pushed
    // after ir_builder_push_scope() will be above the watermark and are
    // automatically discarded by ir_builder_pop_scope().
    // ir_builder_get_symbol_value scans in reverse so the newest entry wins.
    builder->symbol_map.push_back({symbol, value});
}

static IRValue* ir_builder_get_symbol_value(IRBuilder* builder, const Symbol* symbol) {
    IRBindingProfileScope profile(ir_function_profile_state.symbol_bindings);
    // Scan in reverse so the newest (innermost) binding shadows older ones.
    for (size_t i = builder->symbol_map.size(); i-- > 0;) {
        if (builder->symbol_map[i].symbol == symbol) {
            profile.comparisons(builder->symbol_map.size() - i);
            return builder->symbol_map[i].value;
        }
    }
    profile.comparisons(builder->symbol_map.size());
    return nullptr;
}

static IRValue* ir_builder_get_local_var(IRBuilder* builder, const char* name) {
    IRBindingProfileScope profile(ir_function_profile_state.local_bindings);
    // Scan in reverse so the newest (innermost) binding shadows older ones.
    for (size_t i = builder->local_vars.size(); i-- > 0;) {
        if (strcmp(builder->local_vars[i].name, name) == 0) {
            profile.comparisons(builder->local_vars.size() - i);
            return builder->local_vars[i].value;
        }
    }
    profile.comparisons(builder->local_vars.size());
    return nullptr;
}

static void ir_builder_set_local_var(IRBuilder* builder, const char* name, IRValue* value) {
    // Always append a new entry rather than updating in-place.
    // This enables correct variable shadowing: inner scopes add entries on top,
    // and ir_builder_get_local_var scans in reverse to find the newest binding.
    // ir_builder_pop_scope() truncates back to the scope watermark, automatically
    // removing all entries added in the inner scope.
    builder->local_vars.push_back({vj_heap_strdup(name), value});
}


/**
 * Push an IR scope frame, recording the current symbol_map and local_vars
 * watermarks.  Call before entering any block, loop, if-let branch, or
 * match arm that can introduce new variable bindings.
 */
static void ir_builder_push_scope(IRBuilder* builder) {
    assert(builder->scope_stack_top < IR_SCOPE_STACK_MAX &&
           "IR scope nesting depth exceeds IR_SCOPE_STACK_MAX");
    builder->scope_stack[builder->scope_stack_top].sym_watermark = builder->symbol_map.size();
    builder->scope_stack[builder->scope_stack_top].local_watermark = builder->local_vars.size();
    builder->scope_stack_top++;
}

/**
 * Pop the innermost IR scope frame, freeing all local_vars names added since
 * the matching push and restoring both map counts to their watermarks.
 */
static void ir_builder_pop_scope(IRBuilder* builder) {
    assert(builder->scope_stack_top > 0 && "ir_builder_pop_scope called without matching push");
    builder->scope_stack_top--;
    size_t const local_wm = builder->scope_stack[builder->scope_stack_top].local_watermark;
    size_t const sym_wm = builder->scope_stack[builder->scope_stack_top].sym_watermark;
    /* Free names of local vars added in this scope. */
    while (builder->local_vars.size() > local_wm) {
        vj_heap_free(builder->local_vars.back().name);
        builder->local_vars.pop_back();
    }
    builder->symbol_map.resize(sym_wm);
}

// ============================================================================
// Type Resolution
// ============================================================================

static IRType* ir_builder_resolve_type_name(IRBuilder* builder, const char* name, size_t length) {
    // Handle primitive types by comparing type name strings
    if (length == 3 && strncmp(name, "int", 3) == 0) {
        return ir_type_create_primitive(IR_TYPE_I64);
    }
    if (length == 5 && strncmp(name, "float", 5) == 0) {
        return ir_type_create_primitive(IR_TYPE_F64);
    }
    if (length == 4 && strncmp(name, "bool", 4) == 0) {
        return ir_type_create_primitive(IR_TYPE_I1);
    }
    if (length == 4 && strncmp(name, "void", 4) == 0) {
        return ir_type_create_primitive(IR_TYPE_VOID);
    }
    if (length == 6 && strncmp(name, "string", 6) == 0) {
        return ir_type_create_primitive(IR_TYPE_STRING);
    }
    if (length == 3 && strncmp(name, "str", 3) == 0) {
        return ir_type_create_primitive(IR_TYPE_STRING);
    }
    if (length == 3 && strncmp(name, "any", 3) == 0) {
        return ir_type_create_primitive(IR_TYPE_ANY);
    }
    if (length == 5 && strncmp(name, "array", 5) == 0) {
        return ir_type_create_array(ir_type_create_primitive(IR_TYPE_ANY), 0);
    }

    // Handle pointer types (e.g., *int, *T)
    if (length > 1 && name[0] == '*') {
        IRType* pointee = ir_builder_resolve_type_name(builder, name + 1, length - 1);
        return ir_type_create_pointer(pointee);
    }

    // VJ dynamic arrays enclose their element type: [T], including [[T]].
    // The historical prefix-length spelling below is a different shape.
    if (length > 2 && name[0] == '[' && name[length - 1] == ']') {
        IRType* element = ir_builder_resolve_type_name(builder, name + 1, length - 2);
        return ir_builder_declared_array_type(builder, element, -1);
    }

    // Handle prefix-length array types (e.g., [10]int).
    if (length > 2 && name[0] == '[') {
        const char* close = static_cast<const char*>(memchr(name, ']', length));
        if (close) {
            size_t const elem_start = (close - name) + 1;
            IRType* elem =
                ir_builder_resolve_type_name(builder, name + elem_start, length - elem_start);
            // For now, treat as dynamic array (size 0)
            return ir_type_create_array(elem, 0);
        }
    }

    // Resolve user-defined types through the active semantic symbol table.
    if (builder && builder->symbols) {
        char type_name_buf[256];
        size_t const copy_len =
            length < sizeof(type_name_buf) - 1 ? length : sizeof(type_name_buf) - 1;
        memcpy(type_name_buf, name, copy_len);
        type_name_buf[copy_len] = '\0';

        Type* best_type =
            ir_builder_resolve_semantic_type_name(builder, builder->symbols, type_name_buf, copy_len);
        if (!best_type && memchr(type_name_buf, '.', copy_len)) {
            char canonical_type_name[512];
            size_t canonical_length = 0;
            for (size_t i = 0; i < copy_len && canonical_length + 2 < sizeof(canonical_type_name);
                 ++i) {
                if (type_name_buf[i] == '.') {
                    canonical_type_name[canonical_length++] = ':';
                    canonical_type_name[canonical_length++] = ':';
                } else {
                    canonical_type_name[canonical_length++] = type_name_buf[i];
                }
            }
            canonical_type_name[canonical_length] = '\0';
            best_type = ir_builder_resolve_semantic_type_name(
                builder, builder->symbols, canonical_type_name, canonical_length);
        }
        if (!best_type && builder->current_inline_module_prefix[0] != '\0') {
            char qualified_type_name[512];
            int const written = snprintf(qualified_type_name, sizeof(qualified_type_name), "%s::%s",
                                         builder->current_inline_module_prefix, type_name_buf);
            if (written > 0 && (size_t)written < sizeof(qualified_type_name)) {
                best_type = ir_builder_resolve_semantic_type_name(
                    builder, builder->symbols, qualified_type_name, (size_t)written);
            }
        }
        if (!best_type) {
            best_type = ir_builder_resolve_unique_qualified_type_suffix(
                builder, builder->symbols, type_name_buf, copy_len);
        }
        if (best_type) {
            return ir_builder_ast_type_to_ir(builder, best_type);
        }
    }

    // Semantic analysis owns declaration validity and rejects unresolved type
    // names. IR signature recovery can still reach this path for a valid
    // imported declaration whose owner metadata is not present in the active
    // symbol table, so preserve the dynamic ABI instead of manufacturing an
    // integer type or raising a duplicate semantic error here.
    return ir_type_create_primitive(IR_TYPE_ANY);
}

// ============================================================================
// String Management
// ============================================================================

static IRValue* ir_builder_get_or_create_string(IRBuilder* builder, const char* str, size_t len) {
    // Check pool
    for (const auto& entry : builder->string_pool) {
        if (entry.length == len && memcmp(entry.string, str, len) == 0) {
            return entry.value;
        }
    }

    IRValue* str_val = ir_value_create_const_string_n(str, len);
    char* pooled = static_cast<char*>(vj_heap_alloc(len + 1));
    if (!pooled) {
        return str_val;
    }
    if (len > 0) {
        memcpy(pooled, str, len);
    }
    pooled[len] = '\0';
    builder->string_pool.push_back({pooled, len, str_val});

    return str_val;
}

// ============================================================================
// Basic Block Management
// ============================================================================

static IRBasicBlock* ir_builder_create_block(IRBuilder* builder, const char* name) {
    if (!builder->current_function) {
        return nullptr;
    }
    return ir_block_create(builder->current_function, name);
}

static void ir_builder_set_insert_point(IRBuilder* builder, IRBasicBlock* block) {
    builder->current_block = block;
}

static bool ir_builder_block_has_terminator(IRBuilder* builder) {
    if (!builder->current_block || !builder->current_block->last_inst) {
        return false;
    }
    return ir_is_terminator(builder->current_block->last_inst);
}

// ============================================================================
// Temporary Value Generation
// ============================================================================

static const char* ir_builder_gen_temp_name(IRBuilder* builder) {
    // Callers pass this directly to IRValue creation, which owns a copy. Keep
    // the scratch name on the stack-like thread local instead of allocating a
    // second temporary heap string for every generated SSA value.
    static thread_local char buffer[32];
    snprintf(buffer, sizeof(buffer), "%%t%u", builder->next_temp_id++);
    return buffer;
}

static IRValue* ir_builder_create_temp(IRBuilder* builder, IRType* type) {
    const char* name = ir_builder_gen_temp_name(builder);
    return ir_value_create_register(type, name);
}

static IRType* ir_builder_resolve_type_expr(IRBuilder* builder, const ASTTypeExpr* type_expr) {
    if (!builder || !type_expr) {
        return ir_type_create_primitive(IR_TYPE_VOID);
    }

    switch (type_expr->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            return ir_builder_resolve_type_name(builder, type_expr->as.named.name,
                                                type_expr->as.named.length);

        case AST_TYPE_ARRAY: {
            IRType* elem = ir_builder_resolve_type_expr(builder, type_expr->as.array.element_type);
            return elem ? ir_builder_declared_array_type(builder, elem, type_expr->as.array.size)
                        : ir_type_create_primitive(IR_TYPE_VOID);
        }

        case AST_TYPE_POINTER: {
            IRType* pointee = ir_builder_resolve_type_expr(builder, type_expr->as.pointer.pointee);
            return pointee ? ir_type_create_pointer(pointee) : ir_type_create_primitive(IR_TYPE_VOID);
        }

        case AST_TYPE_REFERENCE: {
            IRType* referenced =
                ir_builder_resolve_type_expr(builder, type_expr->as.pointer.pointee);
            return referenced ? ir_type_create_pointer(referenced)
                              : ir_type_create_primitive(IR_TYPE_VOID);
        }

        case AST_TYPE_NULLABLE:
#ifdef VJ_CPP_PRODUCT_EXECUTION
        {
            if (!type_expr->as.nullable.inner) {
                ir_builder_set_error(builder, "Missing nullable annotation inner type"); return nullptr;
            }
            auto* optional = ir_type_create_primitive(IR_TYPE_NULLABLE);
            if (!optional) { ir_builder_set_error(builder, "Cannot allocate nullable annotation"); return nullptr; }
            ir_builder_track_type(builder, optional);
            optional->nullable_inner = ir_builder_resolve_type_expr(builder, type_expr->as.nullable.inner);
            return optional->nullable_inner ? optional : nullptr;
        }
#else
            return ir_type_create_primitive(IR_TYPE_ANY);
#endif

        case AST_TYPE_FUNCTION: {
            size_t const param_count = type_expr->as.function.param_count;
            IRType** param_types = nullptr;
            if (param_count > 0) {
                param_types = static_cast<IRType**>(vj_heap_calloc(param_count, sizeof(IRType*)));
                if (!param_types) {
                    return ir_type_create_primitive(IR_TYPE_VOID);
                }
                for (size_t i = 0; i < param_count; ++i) {
                    param_types[i] =
                        ir_builder_resolve_type_expr(builder, type_expr->as.function.param_types[i]);
                }
            }

            IRType* return_type = type_expr->as.function.return_type
                                      ? ir_builder_resolve_type_expr(
                                            builder, type_expr->as.function.return_type)
                                      : ir_type_create_primitive(IR_TYPE_VOID);
            IRType* fn_type =
                ir_type_create_function_ex(return_type, param_types, param_count, false);
            vj_heap_free(param_types);
            return fn_type ? fn_type : ir_type_create_primitive(IR_TYPE_VOID);
        }

        case AST_TYPE_APPLIED: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (vj_is_source_task_application(type_expr)) {
                if (type_expr->as.applied.arg_count != 1 || !type_expr->as.applied.type_args) {
                    ir_builder_set_error(builder, "Task requires one checked completion type");
                    return nullptr;
                }
                IRType* task = ir_type_create_primitive(IR_TYPE_TASK);
                if (!task) {
                    ir_builder_set_error(builder, "Cannot allocate checked Task signature");
                    return nullptr;
                }
                ir_builder_track_type(builder, task);
                task->task_result = ir_builder_resolve_type_expr(
                    builder, type_expr->as.applied.type_args[0]);
                if (!task->task_result || builder->has_error) return nullptr;
                return task;
            }
#endif

            IRType* base = type_expr->as.applied.base
                               ? ir_builder_resolve_type_expr(builder, type_expr->as.applied.base)
                               : nullptr;
            if (!vj::IRTypeView{base}.is_struct()) {
                return base ? base : ir_type_create_primitive(IR_TYPE_VOID);
            }

            IRType* applied = static_cast<IRType*>(vj_heap_calloc(1, sizeof(IRType)));
            if (!applied) {
                return base;
            }
            *applied = *base;

            char identity[512] = {0};
            ir_builder_append_ast_type_identity(type_expr, identity, sizeof(identity), 0);
            if (identity[0] != '\0') {
                applied->name = vj_heap_strdup(identity);
                applied->name_length = strlen(identity);
            }
            return applied;
        }

        case AST_TYPE_UNION:
#ifdef VJ_CPP_PRODUCT_EXECUTION
        {
            const auto& alternatives = type_expr->as.union_type;
            if (!alternatives.member_count || !alternatives.members) {
                ir_builder_set_error(builder, "Invalid union annotation"); return nullptr;
            }
            auto* sum = ir_type_create_primitive(IR_TYPE_UNION);
            if (!sum) { ir_builder_set_error(builder, "Cannot allocate union annotation"); return nullptr; }
            sum->union_type.variants = static_cast<IRType**>(vj_heap_calloc(alternatives.member_count, sizeof(IRType*)));
            if (!sum->union_type.variants) { vj_heap_free(sum); ir_builder_set_error(builder, "Cannot allocate union annotation alternatives"); return nullptr; }
            sum->union_type.variant_count = alternatives.member_count;
            ir_builder_track_type(builder, sum);
            for (size_t index = 0; index < alternatives.member_count; ++index) {
                if (!alternatives.members[index]) {
                    ir_builder_set_error(builder, "Missing union annotation alternative"); return nullptr;
                }
                sum->union_type.variants[index] = ir_builder_resolve_type_expr(builder, alternatives.members[index]);
                if (!sum->union_type.variants[index]) return nullptr;
            }
            return sum;
        }
#else
            // Historical boxed representation used by the legacy backend.
            return ir_type_create_primitive(IR_TYPE_ANY);
#endif

        default:
            return ir_type_create_primitive(IR_TYPE_VOID);
    }
}

}  // namespace vj::ir
// NOLINTEND(clang-analyzer-unix.Malloc)
// NOLINTEND(readability-function-size)
#include "vj/ast.hpp"
