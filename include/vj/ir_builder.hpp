#ifndef VJ_IR_BUILDER_HPP
#define VJ_IR_BUILDER_HPP

#include "vj/ir.hpp"
#include "../../include/vj/ast.hpp"
#include "../../include/vj/symbol_table.hpp"
#include "../../include/vj/type.hpp"
#include <stdbool.h>

// ============================================================================
// IR Builder - Translates AST to IR
// ============================================================================

struct IRBuilder;
struct VJModuleLoader;

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Builder Construction
// ============================================================================

/**
 * Create a new IR builder for a module
 */
IRBuilder* ir_builder_create(const char* module_name);

/**
 * Destroy the IR builder
 */
void ir_builder_destroy(IRBuilder* builder);

/**
 * Get the constructed module (transfers ownership)
 */
IRModule* ir_builder_get_module(IRBuilder* builder);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * Check if builder has encountered an error
 */
bool ir_builder_has_error(IRBuilder* builder);

/**
 * Get error message (returns NULL if no error)
 */
const char* ir_builder_get_error(IRBuilder* builder);

// ============================================================================
// High-Level Translation
// ============================================================================

/**
 * Build IR for entire program
 * Returns true on success, false on error
 */
bool ir_builder_build_program(IRBuilder* builder,
                               ASTProgram* program,
                               SymbolTable* symbols,
                               VJModuleLoader* module_loader);

/**
 * When enabled, stdlib modules under stdlib/ are not codegen'd; imported
 * stdlib functions become external declarations resolved from libvj_stdlib_native.o.
 */
void ir_builder_set_prebuilt_stdlib_link(IRBuilder* builder, bool enabled);

/**
 * When enabled, semantic-interface modules are supplied by an installed
 * bytecode aggregate and are not rehydrated from source in this IR unit.
 */
void ir_builder_set_installed_bytecode_aggregate(IRBuilder* builder, bool enabled);

/**
 * When enabled, skip emitting user main and __vj_init (object bundle builds).
 */
void ir_builder_set_bundle_object_mode(IRBuilder* builder, bool enabled);

/**
 * Split native build: compile only own_module_path into this IR unit; stdlib and
 * sibling app modules become external link symbols. is_entry controls main/__vj_init.
 */
void ir_builder_set_split_app_module(IRBuilder* builder, const char* own_module_path,
                                     bool is_entry);

/**
 * Exclude one top-level function from ordinary IR/bytecode emission. This is
 * for an alternate, explicitly selected execution owner such as Workflow IR;
 * the function is not replaced with a stub or a no-op.
 */
void ir_builder_set_excluded_function(IRBuilder* builder, const char* function_name,
                                      size_t function_name_length);
void ir_builder_set_lazy_function_bodies(IRBuilder* builder, bool enabled);
/** Select source function identities that must be built eagerly in a lazy IR unit. */
void ir_builder_set_eager_function_names(IRBuilder* builder,
                                         const char* const* function_names,
                                         size_t function_name_count);
/**
 * Compile a one-function lazy module without recursively rebuilding imported
 * implementation/support metadata already authenticated by its owner loader.
 */
void ir_builder_set_transient_lazy_module(IRBuilder* builder, bool enabled);
bool ir_builder_materialize_function_body(IRBuilder* builder, ASTDecl* func_decl,
                                           SymbolTable* symbols);
/** Materialize several lazy function bodies under one builder transaction. */
bool ir_builder_materialize_function_bodies(IRBuilder* builder,
                                            ASTDecl* const* func_decls,
                                            size_t func_decl_count,
                                            SymbolTable* symbols);
/** Materialize one deferred function by its canonical IR name. */
bool ir_builder_materialize_function_by_name(IRBuilder* builder,
                                             const char* function_name,
                                             IRFunction** materialized_function_out);
/**
 * Materialize deferred function bodies reachable from the checked product
 * entry. Semantic checking remains eager; this only limits executable IR
 * construction. Returns the number of bodies emitted when requested.
 */
bool ir_builder_materialize_reachable_function_bodies(IRBuilder* builder,
                                                       size_t* materialized_count);
SymbolTable* ir_builder_get_hydrated_module_symbols(IRBuilder* builder,
                                                     const char* module_path);

/**
 * Whether a resolved module path belongs to the prebuilt stdlib bundle.
 */
bool ir_module_path_is_prebuilt_stdlib(const char* path);

/**
 * Build IR for a single function declaration
 * Returns the created IRFunction or NULL on error
 */
IRFunction* ir_builder_build_function(IRBuilder* builder,
                                       ASTDecl* func_decl,
                                       SymbolTable* symbols);

// ============================================================================
// Statement Translation
// ============================================================================

/**
 * Translate a statement to IR
 * Returns true on success
 */
bool ir_builder_translate_stmt(IRBuilder* builder,
                                ASTStmt* stmt,
                                SymbolTable* symbols);

// ============================================================================
// Expression Translation
// ============================================================================

/**
 * Translate an expression to IR
 * Returns the resulting IRValue or NULL on error
 */
IRValue* ir_builder_translate_expr(IRBuilder* builder,
                                    ASTExpr* expr,
                                    SymbolTable* symbols);

// ============================================================================
// Type Conversion
// ============================================================================

/**
 * Convert AST Type to IR Type
 */
IRType* ir_builder_ast_type_to_ir(IRBuilder* builder, Type* ast_type);

/**
 * Get IR type for an expression (uses type inference if needed)
 */
IRType* ir_builder_get_expr_type(IRBuilder* builder,
                                  ASTExpr* expr,
                                  SymbolTable* symbols);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif // VJ_IR_BUILDER_H
