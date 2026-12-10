/**
 * @file semantic_analyzer.h
 * @brief Multi-Pass Semantic Analysis for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Multi-pass semantic analysis coordinator:
 * - Pass 1: Declaration Collection - Collect all declarations before processing bodies
 * - Pass 2: Type Resolution - Resolve all type references and build type information
 * - Pass 3: Validation - Validate semantic rules (type checking, control flow, etc.)
 */

#ifndef VJ_SEMANTIC_ANALYZER_HPP
#define VJ_SEMANTIC_ANALYZER_HPP

#include "vj/semantic_declaration_catalogue.hpp"
#include "vj/type.hpp"
#include "vj/checked_parameter_environment.hpp"
#include "vj/symbol_table.hpp"
#include "vj/scope.hpp"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/checked_call_fact.hpp"
#include "vj/checked_body_fact.hpp"
#include "vj/module.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct VJModuleLoader;
namespace vj { class PackageCompilationSession; }
struct VJModule;

// Borrowed from one loader session. Declaration collection owns publication;
// resetting/rechecking the analyzer invalidates the complete edge table.
struct CheckedModuleEdge {
    const ASTDecl* declaration;
    const VJModule* definition_owner;
};

// A static edge may be an import or a module re-export. The spelling is used
// only by admission; executable consumers use its canonical definition owner.
inline const char* semantic_static_module_specifier(const ASTDecl& declaration,
                                                   size_t& length) noexcept {
    length = 0;
    if (declaration.type == ASTDeclType::DECL_IMPORT && declaration.as.import) {
        length = declaration.as.import->module_path_length;
        return declaration.as.import->module_path;
    }
    if (declaration.type != ASTDeclType::DECL_EXPORT || !declaration.as.export_decl) return nullptr;
    const auto& exported = *declaration.as.export_decl;
    if (exported.kind == EXPORT_NAMED) {
        length = exported.as.named.from_module_length;
        return exported.as.named.from_module;
    }
    if (exported.kind == EXPORT_ALL || exported.kind == EXPORT_ALL_AS) {
        length = exported.as.reexport.from_module_length;
        return exported.as.reexport.from_module;
    }
    return nullptr;
}

// ============================================================================
// Analysis Pass Types
// ============================================================================

/**
 * @brief Identifies each analysis pass
 */
enum SemanticPassType {
    SEMANTIC_PASS_DECL_COLLECTION = 0,  ///< Collect all declarations
    SEMANTIC_PASS_TYPE_RESOLUTION = 1,  ///< Resolve all type references
    SEMANTIC_PASS_VALIDATION = 2,       ///< Validate semantic rules
    SEMANTIC_PASS_COUNT = 3,            ///< Total number of passes
};

/**
 * @brief Status of a single analysis pass
 */
enum PassStatus {
    PASS_STATUS_NOT_STARTED,    ///< Pass has not begun
    PASS_STATUS_IN_PROGRESS,    ///< Pass is currently running
    PASS_STATUS_COMPLETED,      ///< Pass completed successfully
    PASS_STATUS_FAILED,         ///< Pass failed with errors
    PASS_STATUS_SKIPPED,        ///< Pass was skipped (due to earlier errors)
};

/**
 * @brief Result of a single analysis pass
 */
struct PassResult {
    PassStatus status;           ///< Status of the pass
    size_t error_count;          ///< Number of errors found
    size_t warning_count;        ///< Number of warnings found
    uint64_t duration_ns;        ///< Pass duration in nanoseconds
};

/**
 * @brief Semantic error categories
 */
enum SemanticErrorCode {
    SEMANTIC_ERR_NONE = 0,

    // Declaration errors (Pass 1)
    SEMANTIC_ERR_DUPLICATE_DECLARATION,     ///< Symbol declared twice
    SEMANTIC_ERR_INVALID_DECLARATION,       ///< Malformed declaration

    // Type resolution errors (Pass 2)
    SEMANTIC_ERR_UNDEFINED_TYPE,            ///< Type not found
    SEMANTIC_ERR_TYPE_MISMATCH,             ///< Type mismatch

    // Validation errors (Pass 3)
    SEMANTIC_ERR_UNDEFINED_SYMBOL,          ///< Symbol not found
    SEMANTIC_ERR_INVALID_OPERATION,         ///< Invalid operation for type

    SEMANTIC_ERR_INTERNAL,                  ///< Internal error
};

/**
 * @brief Severity of semantic analysis errors
 */
enum SemanticSeverity {
    SEMANTIC_SEVERITY_ERROR,     ///< Compilation error
    SEMANTIC_SEVERITY_WARNING,   ///< Warning
    SEMANTIC_SEVERITY_INFO,      ///< Informational
};

/**
 * @brief A single semantic analysis error
 */
struct SemanticError {
    SemanticErrorCode code;          ///< Error code
    SemanticSeverity severity;       ///< Error severity
    const char* message;             ///< Error message
    const char* symbol_name;         ///< Related symbol (if any)
    const char* file_path;           ///< Owning module/source path (VLDD-003)
    uint32_t line;                   ///< Line number inside file_path
    uint32_t column;                 ///< Column number
    SemanticPassType pass;           ///< Pass that detected the error
    struct SemanticError* next;      ///< Next error in list
};

/**
 * @brief Per-pass statistics
 */
struct PassStats {
    uint64_t duration_ns;            ///< Pass duration
    size_t declarations_processed;   ///< Declarations processed
    size_t statements_checked;       ///< Statements checked
    size_t expressions_checked;      ///< Expressions checked
    size_t errors_found;             ///< Errors found
    size_t warnings_found;           ///< Warnings found
};

/**
 * @brief Overall analysis statistics
 */
struct AnalysisStats {
    PassStats pass_stats[SEMANTIC_PASS_COUNT];  ///< Stats per pass
    uint64_t total_duration_ns;                  ///< Total analysis time
    size_t total_errors;                         ///< Total errors
    size_t total_warnings;                       ///< Total warnings
};

/**
 * @brief Configuration options for semantic analysis
 */
struct SemanticConfig {
    // Analysis control
    bool run_declaration_collection;     ///< Run Pass 1 (default: true)
    bool run_type_resolution;            ///< Run Pass 2 (default: true)
    bool run_validation;                 ///< Run Pass 3 (default: true)

    // Error handling
    bool stop_on_first_error;            ///< Stop analysis on first error
    bool warnings_as_errors;             ///< Treat warnings as errors
    bool show_all_errors;                ///< Show all errors

    // Performance
    bool enable_profiling;               ///< Enable pass timing

    // Lazy source execution
    bool defer_function_bodies;           ///< Defer non-entry function bodies until demand

    // Optional standard-library source root for embedded compiler hosts whose
    // process executable is not the VJ compiler executable.
    const char* std_lib_path;
};

/**
 * @brief Get default semantic analysis configuration
 * @return Default configuration
 */
SemanticConfig semantic_config_default(void);

/**
 * @brief Main semantic analyzer context
 *
 * Coordinates multiple passes:
 * 1. Declaration Collection - Collect all top-level declarations
 * 2. Type Resolution - Resolve all type references
 * 3. Validation - Validate semantic rules
 */
struct SemanticAnalyzer {
    vj::semantic::SemanticDeclarationCatalogue declarations;

    // Core components
    TypeContext* type_ctx;               ///< Type context
    SymbolTable* symbol_table;           ///< Symbol table
    Arena* arena;                        ///< Memory arena
    VJModuleLoader* module_loader;       ///< Session loader, or standalone owned loader
    bool owns_module_loader;             ///< Only standalone analyzers release the loader
    vj::PackageCompilationSession* package_session; ///< Shared source package identity index
    // Root-package migration boundary: collect all local declaration
    // interfaces before binding imports. Dependency analyzers keep the
    // immediate legacy behavior until the package owner can publish checked
    // identities for them as well.
    bool defer_import_binding = false;
    std::vector<struct ASTDecl*> pending_import_bindings;

    // Configuration
    SemanticConfig config;               ///< Analysis configuration

    // Pass state
    PassResult pass_results[SEMANTIC_PASS_COUNT];  ///< Results of each pass
    SemanticPassType current_pass;       ///< Currently running pass

    // Error handling
    SemanticError* errors;               ///< First error
    SemanticError* errors_tail;          ///< Last error
    size_t error_count;                  ///< Total errors
    size_t warning_count;                ///< Total warnings

    // Statistics
    AnalysisStats stats;                 ///< Analysis statistics

    // Analysis state
    bool has_errors;                     ///< Whether any errors occurred
    bool analysis_complete;              ///< Whether full analysis completed
    // Cached syntax feature gate for the workflow-only validation walkers.
    // Most application modules do not contain workflow controls or data
    // placement markers; avoid walking those bodies three additional times.
    bool workflow_validation_scanned = false;
    bool workflow_validation_required = false;
    
    // Lambda context - tracks enclosing function during lambda analysis
    struct ASTDecl* current_function_decl; ///< Currently processing function (for lambda capture)
    
    // Source file path (for resolving relative imports)
    const char* source_path;             ///< Path of the file being analyzed

    // The loader's standard-library root is canonicalized when the analyzer
    // is created. Reuse that authenticated identity during declaration
    // collection and validation instead of repeating filesystem canonicalization
    // for every imported function.
    const char* canonical_stdlib_path;    ///< Canonical standard-library root

    // Program currently being analyzed, used by compile-time evaluation during
    // semantic resolution so product entrypoints share the type-checker
    // comptime diagnostic contract.
    ASTProgram* current_program;         ///< Current program for comptime evaluation
    const ASTProgram* checked_module_program;
    std::vector<CheckedModuleEdge> checked_module_edges;
    // Published once per successful semantic call site. Lowering consumes this
    // immutable index instead of rediscovering call targets from source bodies.
    std::vector<CheckedCallFact> checked_call_facts;
    std::unordered_set<CheckedCallFactKey, CheckedCallFactKeyHash> checked_call_fact_keys;
    std::unordered_map<const ASTFuncDecl*, CheckedBodySummary> checked_body_summaries;
    // Global initializers are expression owners without a function frame.
    // Keep their checked topology separate from function body ownership so
    // execution admission can consume it without inventing a fake function.
    std::unordered_map<const ASTDecl*, CheckedBodySummary> checked_global_summaries;
    const ASTProgram* checked_export_program;
    VJModule* checked_export_surface; // Owns its export hash table until loader transfer.


    // During lazy source execution, only this function body is promoted from
    // declaration-only state. Other non-entry bodies remain deferred.
    struct ASTDecl* body_materialization_target;

    // A startup/profile promotion can authenticate several function bodies in
    // one type-resolution and validation transaction. Keeping the target set
    // on the analyzer avoids rebuilding the checker once per function while
    // preserving the existing single-target API.
    std::vector<struct ASTDecl*> body_materialization_targets;
    // Borrowed only during scoped declaration signature resolution.
    std::vector<vj::semantic::CheckedParameterBound> parameter_assumptions;

    // Imported function signatures are immutable within one analyzer and one
    // package query generation. Reusing the authenticated Type* prevents
    // every call site from rebuilding the same generic/array signature while
    // preserving the analyzer's TypeContext ownership boundary.
    std::unordered_map<const struct ASTFuncDecl*, Type*> imported_function_type_cache;

};

// ============================================================================
// Analyzer Lifecycle
// ============================================================================

/**
 * @brief Create a new semantic analyzer
 * @param config Analysis configuration (use NULL for defaults)
 * @param type_ctx Type context for type operations
 * @param arena Memory arena for allocations
 * @param session_loader Borrowed compilation loader; must outlive this analyzer
 * @return New analyzer or NULL on failure
 */
SemanticAnalyzer* semantic_analyzer_create(const SemanticConfig* config,
                                          TypeContext* type_ctx,
                                          Arena* arena,
                                          VJModuleLoader* session_loader = nullptr);

/**
 * @brief Destroy a semantic analyzer
 * @param analyzer Analyzer to destroy
 */
void semantic_analyzer_destroy(SemanticAnalyzer* analyzer);

/**
 * @brief Reset analyzer state for reuse
 * @param analyzer Analyzer to reset
 */
void semantic_analyzer_reset(SemanticAnalyzer* analyzer);

/**
 * @brief Register builtin functions and types in the symbol table
 * @param analyzer The semantic analyzer
 * @return true if registration was successful
 * 
 * This should be called after creating the analyzer and before analyzing
 * user code. The component product publishes builtin types and callable core
 * capabilities from their checked host contracts. Library operations enter
 * through ordinary checked imports; legacy VM declarations are a separate scope.
 */
bool semantic_register_builtins(SemanticAnalyzer* analyzer);

namespace vj::semantic {
// Publish compiler-owned host contracts before intrinsic package admission.
// This is idempotent and leaves contracts with unavailable nominal owners
// deferred until their normal semantic boundary.
bool semantic_publish_compiler_host_contracts(SemanticAnalyzer* analyzer);
}

/** Prepare project-root and module-resolution ownership for source_path. */
bool semantic_prepare_source_context(SemanticAnalyzer* analyzer);

// ============================================================================
// Analysis Execution
// ============================================================================

/**
 * @brief Run full semantic analysis on a program
 * @param analyzer The semantic analyzer
 * @param program AST program to analyze
 * @return true if analysis completed without errors
 */
bool semantic_analyze(SemanticAnalyzer* analyzer, ASTProgram* program);

/** Materialize semantic state for one deferred function body in-place. */
bool semantic_materialize_function_body(SemanticAnalyzer* analyzer,
                                         ASTProgram* program,
                                         struct ASTDecl* function_decl);
bool semantic_materialize_function_bodies(SemanticAnalyzer* analyzer,
                                           ASTProgram* program,
                                           struct ASTDecl* const* function_decls,
                                           size_t function_decl_count);



/**
 * @brief Run a specific analysis pass
 * @param analyzer The semantic analyzer
 * @param program AST program to analyze
 * @param pass Which pass to run
 * @return true if pass completed without errors
 */
bool semantic_run_pass(SemanticAnalyzer* analyzer,
                      ASTProgram* program,
                      SemanticPassType pass);

/**
 * @brief Run Pass 1: Declaration Collection
 * @param analyzer The semantic analyzer
 * @param program AST program to analyze
 * @return true if pass completed without errors
 */
bool semantic_pass_decl_collection(SemanticAnalyzer* analyzer, ASTProgram* program);

/**
 * @brief Rebuild only source-module import bindings on a restored symbol table.
 * @param analyzer Semantic analyzer owning the restored symbol table
 * @param program Source AST whose imports should be collected
 * @return true if import collection added no semantic errors
 */
bool semantic_collect_import_declarations(SemanticAnalyzer* analyzer, ASTProgram* program);

/** Prepare a restored source AST for deferred body materialization. */
bool semantic_prepare_deferred_source_program(SemanticAnalyzer* analyzer, ASTProgram* program);

/**
 * @brief Run Pass 2: Type Resolution
 * @param analyzer The semantic analyzer
 * @param program AST program to analyze
 * @return true if pass completed without errors
 */
bool semantic_pass_type_resolution(SemanticAnalyzer* analyzer, ASTProgram* program);

/**
 * @brief Run Pass 3: Validation
 * @param analyzer The semantic analyzer
 * @param program AST program to analyze
 * @return true if pass completed without errors
 */
bool semantic_pass_validation(SemanticAnalyzer* analyzer, ASTProgram* program);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * @brief Add a semantic error
 * @param analyzer The semantic analyzer
 * @param code Error code
 * @param severity Error severity
 * @param message Error message
 * @param line Line number
 * @param column Column number
 */
void semantic_add_error(SemanticAnalyzer* analyzer,
                       SemanticErrorCode code,
                       SemanticSeverity severity,
                       const char* message,
                       uint32_t line,
                       uint32_t column);

/**
 * @brief Add a semantic error with symbol name
 */
void semantic_add_error_symbol(SemanticAnalyzer* analyzer,
                              SemanticErrorCode code,
                              SemanticSeverity severity,
                              const char* symbol_name,
                              const char* message,
                              uint32_t line,
                              uint32_t column);

/**
 * @brief Add a semantic error with an explicit owning source path (VLDD-003).
 *
 * Use this when propagating dependency diagnostics into an importer so the
 * span stays owned by the failing module rather than the import site.
 */
void semantic_add_error_at(SemanticAnalyzer* analyzer,
                           SemanticErrorCode code,
                           SemanticSeverity severity,
                           const char* file_path,
                           const char* symbol_name,
                           const char* message,
                           uint32_t line,
                           uint32_t column);

/**
 * @brief Check if analyzer has errors
 */
bool semantic_has_errors(const SemanticAnalyzer* analyzer);

/**
 * @brief Get error count from analyzer
 */
size_t semantic_analyzer_error_count(const SemanticAnalyzer* analyzer);

/**
 * @brief Get warning count
 */
size_t semantic_warning_count(const SemanticAnalyzer* analyzer);

/**
 * @brief Get first error
 */
const SemanticError* semantic_first_error(const SemanticAnalyzer* analyzer);

/**
 * @brief Print all semantic errors
 */
void semantic_print_errors(const SemanticAnalyzer* analyzer);

// ============================================================================
// Results and Statistics
// ============================================================================

/**
 * @brief Get result of a specific pass
 */
const PassResult* semantic_get_pass_result(const SemanticAnalyzer* analyzer,
                                           SemanticPassType pass);

/**
 * @brief Get pass status as string
 */
const char* semantic_pass_status_name(PassStatus status);

/**
 * @brief Get pass type as string
 */
const char* semantic_pass_type_name(SemanticPassType pass);


/**
 * @brief Get analysis statistics
 */
const AnalysisStats* semantic_get_stats(const SemanticAnalyzer* analyzer);

/**
 * @brief Print analysis statistics
 */
void semantic_print_stats(const SemanticAnalyzer* analyzer);

/**
 * @brief Print detailed pass information
 */
void semantic_print_pass_info(const SemanticAnalyzer* analyzer);

/**
 * @brief Print detailed profiling report
 * @param analyzer The semantic analyzer
 */
void semantic_print_profiling_report(const SemanticAnalyzer* analyzer);

/**
 * @brief Get profiling data as formatted string
 * @param analyzer The semantic analyzer
 * @param buffer Buffer to write to
 * @param buffer_size Size of buffer
 * @return Number of characters written
 */
size_t semantic_get_profiling_report(const SemanticAnalyzer* analyzer,
                                    char* buffer,
                                    size_t buffer_size);

/**
 * @brief Get timing for a specific pass in milliseconds
 * @param analyzer The semantic analyzer
 * @param pass Pass to query
 * @return Duration in milliseconds, or 0.0 if not available
 */
double semantic_get_pass_time_ms(const SemanticAnalyzer* analyzer,
                                SemanticPassType pass);

/**
 * @brief Get total analysis time in milliseconds
 * @param analyzer The semantic analyzer
 * @return Total duration in milliseconds
 */
double semantic_get_total_time_ms(const SemanticAnalyzer* analyzer);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Check if a pass is enabled in configuration
 */
bool semantic_is_pass_enabled(const SemanticAnalyzer* analyzer,
                              SemanticPassType pass);

/**
 * @brief Check if we should stop on errors
 */
bool semantic_should_stop(const SemanticAnalyzer* analyzer);

/**
 * @brief Enter a scope for analysis
 */
Scope* semantic_enter_scope(SemanticAnalyzer* analyzer,
                            ScopeType type,
                            const char* name);

/**
 * @brief Exit current scope
 */
void semantic_exit_scope(SemanticAnalyzer* analyzer);

/**
 * @brief Get current scope
 */
Scope* semantic_current_scope(const SemanticAnalyzer* analyzer);

/**
 * @brief Resolve a type annotation string to a Type
 */
Type* semantic_resolve_type(SemanticAnalyzer* analyzer,
                            const char* type_name,
                            size_t name_length);

// ============================================================================
// Lambda Analysis
// ============================================================================

/**
 * @brief Analyze a lambda expression for captures and type inference
 * @param analyzer The semantic analyzer
 * @param expr The lambda expression to analyze
 * @param expected_type Expected type (for contextual type inference, may be NULL)
 * @return The inferred function type, or NULL on error
 *
 * This performs:
 * 1. Capture analysis - identifies variables captured from outer scopes
 * 2. Parameter type inference - infers types from context or explicit annotations
 * 3. Return type inference - infers return type from body expression/statements
 */
Type* semantic_analyze_lambda(SemanticAnalyzer* analyzer,
                              ASTExpr* expr,
                              Type* expected_type);

/**
 * @brief Infer lambda parameter types from expected function type
 * @param analyzer The semantic analyzer
 * @param lambda The lambda expression
 * @param expected_type Expected function type (may be NULL)
 */
void semantic_infer_lambda_param_types(SemanticAnalyzer* analyzer,
                                       ASTLambdaExpr* lambda,
                                       Type* expected_type);

/**
 * @brief Infer lambda return type from body
 * @param analyzer The semantic analyzer
 * @param lambda The lambda expression
 * @param lambda_scope The lambda's scope
 * @return Inferred return type
 */
Type* semantic_infer_lambda_return_type(SemanticAnalyzer* analyzer,
                                        ASTLambdaExpr* lambda,
                                        Scope* lambda_scope);

#endif // VJ_SEMANTIC_ANALYZER_H
