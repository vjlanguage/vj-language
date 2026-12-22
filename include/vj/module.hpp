/**
 * @file module.h
 * @brief Module system for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * This module implements the module system for vjlanguage, supporting:
 * - Module declaration and namespacing
 * - Import/export mechanism
 * - Module resolution and caching
 * - Circular dependency detection
 * - Nested modules
 *
 * Syntax:
 *   // Module declaration
 *   module mymodule
 *
 *   // Imports
 *   import "path/to/module"
 *   import { foo, bar } from "module"
 *   import * as mod from "module"
 *   import foo as alias from "module"
 *   import foo from module
 *
 *   // Exports
 *   export func myFunc() { ... }
 *   export let myVar = 42
 *   export { foo, bar }
 *   export { foo as alias }
 *   export * from "other_module"
 */

#ifndef VJ_MODULE_HPP
#define VJ_MODULE_HPP

#include "vj/arena.hpp"
#include "vj/checked_artifact_format.hpp"
#include "ast.hpp"
#include "vj/hashtable.hpp"
#include "vj/symbol_table.hpp"
#include "token.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <span>
#include <memory>

namespace vj::semantic { struct SemanticBodyStore; struct SemanticPackOwner; }
#include <vector>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VJModule;
struct VJModuleLoader;
struct VJModuleResolver;
struct VJModuleCache;
struct SemanticAnalyzer;
struct Symbol;
struct TypeContext;
struct VjPackageManifest;
namespace vj { class PackageCompilationSession; }

// ============================================================================
// Module Status
// ============================================================================

/**
 * @brief Module loading status
 */
enum VJModuleStatus {
    MODULE_STATUS_UNLOADED,     // Not yet loaded
    MODULE_STATUS_LOADING,      // Currently being loaded (for cycle detection)
    MODULE_STATUS_LOADED,       // Successfully loaded
    MODULE_STATUS_ERROR,        // Error during loading
};

/**
 * @brief Explicit loader-owned module lifecycle before IR compilation.
 *
 * This tracks the canonical pre-IR state machine for one module:
 * parse -> semantic bind -> finalize.
 * Later IR-stage ownership lives in IRBuilder's per-module phase tracking.
 */
enum VJModuleCompilePhase {
    MODULE_COMPILE_PHASE_NONE = 0,
    MODULE_COMPILE_PHASE_PARSED,
    MODULE_COMPILE_PHASE_SEMANTIC_BOUND,
    MODULE_COMPILE_PHASE_FINALIZED,
};

/**
 * @brief Canonical per-module phase table spanning loader and IR ownership.
 *
 * This is the shared phase ordering for Stage 9 module lifecycle work:
 * loader parse -> loader semantic bind -> loader finalize ->
 * IR globals -> IR local helpers -> IR exported functions -> IR entry points.
 */
enum VJCanonicalModulePhase {
    MODULE_CANONICAL_PHASE_LOADER_PARSE = 0,
    MODULE_CANONICAL_PHASE_LOADER_SEMANTIC_BIND,
    MODULE_CANONICAL_PHASE_LOADER_FINALIZE,
    MODULE_CANONICAL_PHASE_IR_GLOBALS,
    MODULE_CANONICAL_PHASE_IR_LOCAL_HELPERS,
    MODULE_CANONICAL_PHASE_IR_EXPORTED_FUNCTIONS,
    MODULE_CANONICAL_PHASE_IR_ENTRY_POINTS,
    MODULE_CANONICAL_PHASE_COUNT,
};

struct VJCanonicalModulePhaseInfo {
    VJCanonicalModulePhase phase;
    const char* phase_key;
    const char* owner_lane;
};

const VJCanonicalModulePhaseInfo* module_get_canonical_phase_table(size_t* count);
const VJCanonicalModulePhaseInfo* module_get_canonical_phase_info(VJCanonicalModulePhase phase);
VJCanonicalModulePhase module_loader_phase_to_canonical(VJModuleCompilePhase phase);
bool module_canonical_phase_is_ordered(VJCanonicalModulePhase current_phase,
                                       VJCanonicalModulePhase next_phase);

/**
 * @brief Contributor-facing module compile phases shared across loader and IR wording.
 *
 * This list keeps public/contributor wording on one explicit phase story even
 * though the owning source-layer lanes still use finer-grained canonical keys.
 */
enum VJPublicModuleCompilePhase {
    MODULE_PUBLIC_COMPILE_PHASE_PARSE = 0,
    MODULE_PUBLIC_COMPILE_PHASE_SEMANTIC_BIND,
    MODULE_PUBLIC_COMPILE_PHASE_GLOBALS,
    MODULE_PUBLIC_COMPILE_PHASE_LOCAL_HELPER_IR,
    MODULE_PUBLIC_COMPILE_PHASE_EXPORTED_FUNCTION_IR,
    MODULE_PUBLIC_COMPILE_PHASE_FINALIZE,
    MODULE_PUBLIC_COMPILE_PHASE_COUNT,
};

struct VJPublicModuleCompilePhaseInfo {
    VJPublicModuleCompilePhase phase;
    const char* phase_key;
    const char* owner_phase_keys;
    const char* owner_lanes;
};

const VJPublicModuleCompilePhaseInfo* module_get_public_compile_phase_table(size_t* count);
const VJPublicModuleCompilePhaseInfo* module_get_public_compile_phase_info(
    VJPublicModuleCompilePhase phase);
VJPublicModuleCompilePhase module_canonical_phase_to_public(VJCanonicalModulePhase phase);

/**
 * @brief Canonical ownership/reuse states for one loader-owned cached module.
 *
 * These states make the legal loader transitions and fail-closed reuse boundaries
 * explicit across parse, semantic bind, finalize, and error recovery.
 */
enum VJModuleOwnershipState {
    MODULE_OWNERSHIP_STATE_LOADING = 0,
    MODULE_OWNERSHIP_STATE_PARSE_BOUND,
    MODULE_OWNERSHIP_STATE_SEMANTIC_BOUND,
    MODULE_OWNERSHIP_STATE_FINALIZED_SEMANTIC_READY,
    MODULE_OWNERSHIP_STATE_FINALIZED_IR_READY,
    MODULE_OWNERSHIP_STATE_ERROR,
    MODULE_OWNERSHIP_STATE_COUNT,
};

struct VJModuleOwnershipStateInfo {
    VJModuleOwnershipState state;
    const char* state_key;
    const char* legal_next_states;
    const char* fail_closed_contract;
};

const VJModuleOwnershipStateInfo* module_get_ownership_state_table(size_t* count);
const VJModuleOwnershipStateInfo* module_get_ownership_state_info(VJModuleOwnershipState state);
VJModuleOwnershipState module_get_ownership_state(const VJModule* module);

/**
 * @brief Canonical accessor policy for loader-owned cached module state.
 *
 * This table makes each allowed consumer/accessor pair explicit so later
 * semantic and IR stages stop treating raw cached fields as interchangeable.
 */
enum VJModuleAccessorPolicy {
    MODULE_ACCESSOR_POLICY_READY_MODULE_DISCOVERY = 0,
    MODULE_ACCESSOR_POLICY_CACHED_DIAGNOSTICS,
    MODULE_ACCESSOR_POLICY_SEMANTIC_SYMBOL_REUSE,
    MODULE_ACCESSOR_POLICY_IR_AST_REUSE,
    MODULE_ACCESSOR_POLICY_IR_SYMBOL_REUSE,
    MODULE_ACCESSOR_POLICY_ERROR_REPORTING,
    MODULE_ACCESSOR_POLICY_COUNT,
};

struct VJModuleAccessorPolicyInfo {
    VJModuleAccessorPolicy policy;
    const char* consumer_key;
    const char* accessor_name;
    const char* required_state;
    const char* raw_field_replaced;
};

const VJModuleAccessorPolicyInfo* module_get_accessor_policy_table(size_t* count);
const VJModuleAccessorPolicyInfo* module_get_accessor_policy_info(
    VJModuleAccessorPolicy policy);

// ============================================================================
// Import/Export Types
// ============================================================================

/**
 * @brief Import specifier - represents a single imported symbol
 */
struct VJImportSpecifier {
    const char* name;           // Original name in source module
    size_t name_length;
    const char* alias;          // Local alias (NULL if same as name)
    size_t alias_length;
};

/**
 * @brief Import declaration types
 */
enum VJImportKind {
    IMPORT_MODULE_ALIAS,        // import foo from "module" (foo is the module namespace)
    IMPORT_NAMED,               // import { a, b } from "module"
    IMPORT_NAMESPACE,           // import * as mod from "module"
    IMPORT_SIDE_EFFECT,         // import "module" (for side effects only)
};

/**
 * @brief Import declaration
 */
struct VJImportDecl {
    VJImportKind kind;
    const char* module_path;    // Module path/name
    size_t module_path_length;
    VJImportSpecifier* specifiers;
    size_t specifier_count;
    const char* namespace_alias;// For IMPORT_NAMESPACE
    size_t namespace_alias_length;
    // Borrowed canonical module identity published by package admission. This
    // is an in-memory query edge and is intentionally not serialized.
    struct VJModule* resolved_module;
    Location location;
};

/**
 * @brief Export specifier - represents a single exported symbol
 */
struct VJExportSpecifier {
    const char* name;           // Local name
    size_t name_length;
    const char* alias;          // Exported name (NULL if same as name)
    size_t alias_length;
};

/**
 * @brief Export declaration types
 */
enum VJExportKind {
    EXPORT_NAMED,               // export { a, b }
    EXPORT_DECLARATION,         // export func/let/const
    EXPORT_ALL,                 // export * from "module"
    EXPORT_ALL_AS,              // export * as name from "module"
};

struct VJExportNamedData {
    VJExportSpecifier* specifiers;
    size_t specifier_count;
    const char* from_module;
    size_t from_module_length;
};

struct VJExportDeclarationData {
    ASTDecl* declaration;
};

struct VJExportReexportData {
    const char* from_module;
    size_t from_module_length;
    const char* alias;
    size_t alias_length;
};

/**
 * @brief Export declaration
 */
/**
 * @brief Export declaration
 */
struct VJExportDecl {
    VJExportKind kind;
    union {
        VJExportNamedData named;
        VJExportDeclarationData decl;
        VJExportReexportData reexport;
    } as;
    Location location;
};

// ============================================================================
// Module Symbol
// ============================================================================

/**
 * @brief Exported symbol from a module
 */
struct VJModuleSymbol {
    const char* name;           // Public/exported name
    size_t name_length;
    const char* alias;          // Public name retained for API compatibility
    size_t alias_length;
    const char* link_name;      // Declaration name in the origin module
    size_t link_name_length;
    const char* origin_module_path;
    size_t origin_module_path_length;
    bool is_function;
    bool is_type;
    bool is_variable;
    bool is_module;
    uint32_t compiler_host_identity;
    VJModule* module;
    ASTDecl* declaration;       // Original declaration
    const struct Symbol* checked_binding; // Borrowed defining function, never serialized
};

// ============================================================================
// Module Structure
// ============================================================================

/**
 * @brief Represents a compiled/loaded module
 */
/**
 * @brief Durable diagnostic captured when a module fails semantic analysis.
 */
struct VJModuleDiagnostic {
    const char* file_path;
    uint32_t line;
    uint32_t column;
    const char* message;
    struct VJModuleDiagnostic* next;
};

/** Ownership of executable bodies after semantic-interface hydration. */
enum class VJSemanticPackOwnership : uint8_t {
    NONE = 0,
    INSTALLED_AGGREGATE = 1,
    MODULE_BYTECODE_ARTIFACT = 2,
};

/** Semantic pack scope controls which executable owner is expected. */
enum class VJSemanticPackKind : uint8_t {
    INSTALLED_DEPENDENCIES = 0,
    APPLICATION = 1,
};

struct VJModule {
    // Module identification
    const char* name;           // Module name (from module declaration)
    size_t name_length;
    const char* path;           // File path or package path
    size_t path_length;
    const char* resolved_path;  // Absolute resolved path
    size_t resolved_path_length;
    // Module content
    ASTProgram* ast;            // Parsed AST
    VJImportDecl* imports;      // Import declarations
    size_t import_count;
    VJExportDecl* exports;      // Export declarations
    size_t export_count;

    // Exported symbols table
    VJModuleSymbol* symbols;    // All exported symbols
    size_t symbol_count;
    HashTable* symbol_table;    // name -> VJModuleSymbol*

    // Loader-owned semantic symbol table reused by later type-check / IR stages
    // only after the module reaches the finalized-ready loader state.
    void* semantic_symbol_table;  // SymbolTable* from semantic analysis

    // Installed semantic-interface packs are sufficient for import binding but
    // intentionally do not contain executable declaration bodies. Their
    // original interface fingerprints bind them to the separately installed
    // bytecode pack without pretending that synthesized signatures are IR.
    bool semantic_interface_only;
    // True only after a source module's exported signatures have passed
    // semantic analysis. Importers can reuse concrete function signatures
    // from this loader-owned snapshot without resolving the same type graph
    // again in every importing module's TypeContext.
    bool semantic_signatures_validated;
    // Records the semantic loader mode that produced this module. A source
    // hydration loader may finalize declarations while deferring function
    // bodies even while the owning entry loader defers unrelated modules; the
    // lazy compiler must inspect this module-local fact at body promotion.
    bool function_bodies_deferred;
    // Source-owned analyzer retained with the module arena so lazy promotion
    // can validate one function body without reparsing the module.
    SemanticAnalyzer* semantic_analyzer;
    // Borrowed immutable checked body metadata, owned by the canonical loader.
    const vj::semantic::SemanticBodyStore* checked_body_store = nullptr;
    VJSemanticPackOwnership semantic_pack_ownership = VJSemanticPackOwnership::NONE;
    // Set only when the semantic pack authenticated a checked executable
    // owner beside its interface. A declaration-only pack keeps this null;
    // callers must never infer executable ownership from pack kind alone.
    const char* semantic_pack_owner_path = nullptr;
    // Expected exact aggregate pairing admitted with the semantic interface.
    vj::checked_artifact_format::FileFingerprint semantic_pack_owner_fingerprint{};
    // Immutable checked import context and own-source checksum from interface admission.
    const char* checked_context_identity = nullptr;
    const char* checked_source_digest = nullptr;
    // Restored resolver input witness; empty strings record no owning manifest.
    const char* checked_manifest_identity = nullptr;
    const char* checked_manifest_digest = nullptr;
    const char* interface_fingerprint;
    const char* dependency_interface_fingerprint;

    // Dependencies
    VJModule** dependencies;    // Modules this module depends on
    size_t dependency_count;

    // Status
    VJModuleStatus status;
    VJModuleCompilePhase compile_phase;
    const char* error_message;  // If status == MODULE_STATUS_ERROR

    // Durable semantic diagnostics for failed loads (VLDD-003). Kept when the
    // module remains cached in MODULE_STATUS_ERROR so importers can reprint the
    // dependency's owning path/span instead of the import line.
    VJModuleDiagnostic* semantic_diagnostics;

    // Source tracking
    const char* source;         // Original source code
    size_t source_length;

    // Memory management
    Arena* arena;               // Module's memory arena
};

// ============================================================================
// Module Resolver Configuration
// ============================================================================

/**
 * @brief Module resolution configuration
 */
struct VJModuleResolverConfig {
    const char** search_paths;  // Array of paths to search for modules
    size_t search_path_count;
    const char* std_lib_path;   // Path to standard library
    const char* project_root;   // Project root directory
    bool allow_relative;        // Allow relative imports
    bool allow_absolute;        // Allow absolute imports
};

// ============================================================================
// Module Loader
// ============================================================================

/**
 * @brief Module loader - handles loading and caching of modules
 */
struct VJModuleLoader {
    VJModuleCache* cache;       // Module cache
    VJModuleResolverConfig config;
    Arena* arena;               // Memory arena
    bool read_only_view;        // Worker view: may read ready cache entries only
    bool allow_filesystem_fallback; // Permit cache misses to read module files
    bool require_source_free_execution; // Cached image must not re-enter source hydration
    bool defer_function_bodies; // Fast source lane: defer imported body validation until demand
    bool parse_only;            // Frontend graph lane: populate ASTs without semantic recursion
    void* source_implementation_map; // Shared source-owned graph for isolated compiler workers
    VJModuleLoader* source_hydration_loader; // Persistent source loader for lazy implementation hydration
    VJModuleLoader* interface_loader; // Optional authenticated interface owner for import lookup
    void* semantic_pack_owners; // Complete decoded generations; read-only views do not own these.
    void* owned_source_modules; // Constructed module/table owners, independent of cache membership
    void* owned_source_analyzers; // Destructor records, including failed or superseded checks
    void* resolution_cache; // Loader-lifetime module/from-path resolution results
    vj::PackageCompilationSession* package_session; // Active package owner for one source compile
    bool package_compilation_active; // Package discovery/indexing owns import admission

    // Loader-owned CLI entry identity for the current compile/run root.
    const char* cli_entry_path; // Canonical path for the current CLI entry module
    ASTProgram* cli_entry_ast;
    void* cli_entry_symbol_table; // SymbolTable* from the current CLI entry semantic pass

    // Circular dependency tracking
    const char** loading_stack;
    size_t loading_stack_size;
    size_t loading_stack_capacity;

    // Error handling
    // This mirrors the latest loader-owned failure until the next successful
    // load/ready lookup/CLI registration handoff.
    const char* last_error;
    Location error_location;
};

// ============================================================================
// Module Cache
// ============================================================================

/**
 * @brief Cache for loaded modules
 */
struct VJModuleCache {
    Arena* arena;              // Owns cache list allocations
    HashTable* modules;         // resolved_path -> VJModule*
    VJModule** module_list;     // All cached modules in load order
    size_t module_count;
    size_t module_capacity;
};

// ============================================================================
// Module Loader API
// ============================================================================

/**
 * @brief Create a new module loader
 */
VJModuleLoader* module_loader_create(Arena* arena, const VJModuleResolverConfig* config);

/** Attach the package owner used by the ordinary source compilation path. */
void module_loader_attach_package_session(
    VJModuleLoader* loader, vj::PackageCompilationSession* session);

/** Detach the package owner before its storage is released. */
void module_loader_detach_package_session(VJModuleLoader* loader);

/**
 * Create a worker-owned read-only view over a frozen loader cache.
 * The view owns its error/cycle bookkeeping but never mutates the source
 * loader, module cache, or module objects.
 */
VJModuleLoader* module_loader_create_read_only_view(const VJModuleLoader* source);

/** Destroy a view created by module_loader_create_read_only_view(). */
void module_loader_destroy_read_only_view(VJModuleLoader* view);

/**
 * @brief Free module loader
 */
void module_loader_free(VJModuleLoader* loader);

/**
 * @brief Load a module from a path
 * @param loader The module loader
 * @param module_path The raw module import text or absolute module path
 * @param from_path Path of the importing module (canonical source-path input for relative resolution)
 *
 * This is the canonical loader-owned module lookup entrypoint. It normalizes import
 * text, resolves it against the caller source path when needed, canonicalizes the
 * resulting resolved path into the module-cache key, and returns any already-ready
 * cached module before attempting a new source load.
 * @return The loaded module, or NULL on error
 */
VJModule* module_loader_load(VJModuleLoader* loader, const char* module_path,
                             const char* from_path);


/** Admit a module retained by package discovery without resolving or reloading it. */
VJModule* module_loader_admit_parsed_module(VJModuleLoader* loader, VJModule* module);

/**
 * @brief Load a module from source code
 * @param loader The module loader
 * @param source The source code
 * @param source_length Length of source code
 * @param virtual_path Virtual path for the module
 * @return The loaded module, or NULL on error
 */
VJModule* module_loader_load_source(VJModuleLoader* loader, const char* source,
                                    size_t source_length, const char* virtual_path);

/**
 * @brief Register a CLI-owned module into the loader cache using canonical module ownership.
 * This is for entry files that were parsed/semantically analyzed outside module_loader_load().
 * Existing loader-owned semantic state is preserved if already present.
 * @return The cached module entry, or NULL on error.
 */
VJModule* module_loader_register_cli_module(VJModuleLoader* loader, const char* module_path,
                                            ASTProgram* ast, void* semantic_symbol_table,
                                            SemanticAnalyzer* source_owner);

/**
 * @brief Get a cached module by path
 */
// Bind an editor-resolved import to a source snapshot already owned by this loader.
bool module_loader_bind_cached_import(VJModuleLoader* loader, const char* spelling,
                                      const char* importer, const char* snapshot_path);

VJModule* module_loader_get_cached(VJModuleLoader* loader, const char* resolved_path);

/** Get a finalized module that is safe for semantic import reuse. */
VJModule* module_loader_get_semantic_ready_module(VJModuleLoader* loader,
                                                  const char* resolved_path);

/** Look up an already-bound canonical definition owner without filesystem resolution.
 * Source implementations take precedence over declaration-only interfaces.
 * The input must be the defining module's resolved_path, never an import specifier. */
VJModule* module_loader_get_definition_owner(VJModuleLoader* loader,
                                             const char* canonical_path);

/** Register a source-owned implementation without replacing a pack interface cache entry. */
bool module_loader_register_source_implementation(VJModuleLoader* loader, VJModule* module);

/** Resolve a source-owned implementation shared with read-only worker views. */
VJModule* module_loader_get_source_implementation(VJModuleLoader* loader,
                                                   const char* resolved_path);

/** Share the source-owned implementation map with an isolated compiler loader. */
void module_loader_share_source_implementation_map(VJModuleLoader* target,
                                                    const VJModuleLoader* source);

/**
 * Hydrate independent source implementations concurrently and publish them
 * into the owning loader's authenticated implementation map. Imported
 * declarations continue to come from the interface loader; only the selected
 * source roots are parsed and semantically analyzed.
 */
bool module_loader_hydrate_source_implementations(VJModuleLoader* loader,
                                                   const char* const* module_paths,
                                                   size_t module_count,
                                                   size_t* hydrated_count_out);

/**
 * Wait for an in-flight source implementation hydration for one canonical
 * module path, if one exists. Returns the published implementation after the
 * producer completes, or NULL when no producer owns the path.
 */
VJModule* module_loader_wait_for_source_implementation(VJModuleLoader* loader,
                                                        const char* resolved_path);

/**
 * @brief Get a finalized loader-owned module by path.
 *
 * Error, loading, or pre-finalize cache entries are not exposed through this accessor.
 */
VJModule* module_loader_get_ready_module(VJModuleLoader* loader, const char* resolved_path);

/**
 * @brief Resolve a raw import path to the loader's canonical module-path identity.
 *
 * This uses the same resolver and cache-key normalization rules as
 * module_loader_load() without forcing a source load.
 */
bool module_loader_resolve_canonical_path(VJModuleLoader* loader, const char* module_path,
                                          const char* from_path, char* out_canonical_path,
                                          size_t out_canonical_path_size);

/**
 * Return whether two paths identify the same loader cache key.
 *
 * This is the identity check used by package sessions when comparing the
 * canonical entry path with a loader-owned source path.
 */
bool module_loader_paths_share_cache_key(VJModuleLoader* loader, const char* lhs,
                                         const char* rhs);

/**
 * Persist the finalized semantic module graph as one relocatable interface
 * pack. The pack contains declaration signatures, symbol/type ownership, and
 * dependency identity; executable bytecode remains a separate artifact.
 */
// Commit one fully checked pack through a prepared cache batch. Failure leaves
// accepted cache/owner/storage state unchanged and destroys the staged pack.
bool module_loader_publish_semantic_pack(VJModuleLoader* loader,
    std::unique_ptr<vj::semantic::SemanticPackOwner> pack);

bool module_semantic_pack_write(VJModuleLoader* loader, const char* output_path,
                                const char* producer_identity,
                                const char* compile_input_fingerprint,
                                VJSemanticPackKind kind = VJSemanticPackKind::INSTALLED_DEPENDENCIES);

/** Read only producer metadata needed for fast-path selection.
 * Full payload authentication is performed by module_semantic_pack_load() or
 * module_semantic_pack_validate_artifacts() before any state is published. */
bool module_semantic_pack_read_producer(const char* pack_path,
                                        char producer_identity_out[65],
                                        char compile_input_fingerprint_out[65]);

enum class VJSemanticPackAggregateValidation : uint8_t {
    INVALID_PACK = 0,
    NOT_REQUIRED = 1,
    MATCH = 2,
    MISMATCH = 3,
};

/** Classify a failed pack load before the caller chooses its admission path. */
enum class VJSemanticPackLoadOutcome : uint8_t {
    LOADED = 0,
    INVALID_ARTIFACT = 1,
    REJECTED = 2,
    UNRESOLVED_ENTRY_IMPORT = 3,
};

/** Authenticate the semantic-pack payload, then classify its referenced
 * aggregate independently from compiler-input compatibility. */
VJSemanticPackAggregateValidation module_semantic_pack_validate_aggregate(
    const char* pack_path);

/**
 * Authenticate a published semantic pack without hydrating its declarations.
 *
 * This validates the pack envelope, the compiler input fingerprint, and the
 * aggregate bytecode artifact referenced by the pack.  It is intended for
 * launchers that need to decide whether an installed product artifact is safe
 * to start without paying the source-rebuild fallback cost.
 */
bool module_semantic_pack_validate_artifacts(const char* pack_path,
                                             const char* expected_compile_input_fingerprint);

/**
 * Hydrate a relocatable semantic interface pack into an empty/current loader.
 * Validation is fail-closed: no module is published unless the complete pack
 * and every logical module identity resolve successfully.
 */
bool module_semantic_pack_load(VJModuleLoader* loader, TypeContext* type_ctx,
                               const char* pack_path,
                               const char* expected_compile_input_fingerprint);

/**
 * Hydrate only the authenticated dependency closure reachable from a source
 * entry. Type records are structurally validated across the complete pack,
 * while only the transitive type closure rooted at selected module symbols is
 * materialized; module records outside the closure are not published.
 */
bool module_semantic_pack_load_for_entry(
    VJModuleLoader* loader, TypeContext* type_ctx, const char* pack_path,
    const char* expected_compile_input_fingerprint, const char* entry_path,
    const ASTProgram* entry_ast, const char* package_root = nullptr,
    const char* expected_program = nullptr,
    VJSemanticPackLoadOutcome* outcome = nullptr,
    const VJSemanticPackKind* expected_kind = nullptr,
    const std::vector<std::string>* additional_imports = nullptr,
    const vj::PackageCompilationSession* discovered_package = nullptr);

/**
 * @brief Get the canonical CLI entry path for the current loader-owned root identity.
 *
 * Returns NULL unless both pointers match the current CLI entry semantic pass that
 * was registered through module_loader_register_cli_module().
 */
const char* module_loader_get_cli_entry_path(VJModuleLoader* loader, ASTProgram* ast,
                                             void* semantic_symbol_table);

/**
 * @brief Collect modules that are ready for later IR/module collection.
 *
 * Loader-owned readiness for this collector requires the stricter later-IR
 * contract: the module is finalized, semantic symbols are stable, and the
 * IR-visible symbol table is present.
 * Returned modules are ordered deterministically by canonical resolved path.
 *
 * @return Number of collected modules written to out_modules.
 */
size_t module_loader_collect_ready_modules(VJModuleLoader* loader, VJModule** out_modules,
                                           size_t max_modules);

/** Collect finalized modules usable by semantic import/cache planning. */
size_t module_loader_collect_semantic_ready_modules(VJModuleLoader* loader,
                                                    VJModule** out_modules,
                                                    size_t max_modules);

/**
 * @brief Whether a module has reached the finalized loader-owned semantic reuse state.
 *
 * Later semantic reuse only accepts finalized loader-owned modules. Parse-bound
 * and semantic-bound cache entries are still reclaimable and must not feed later
 * semantic or IR stages.
 */
bool module_is_ready_for_semantic_reuse(const VJModule* module);

// The executable package boundary accepts only a canonical source owner whose
// complete semantic body product is published.  Keep this predicate in the
// module owner layer so package admission, checked-graph construction, and
// runtime body lookup cannot disagree about deferred or interface-only state.
bool module_is_body_complete_owner(const VJModule* module) noexcept;

/** Return true only for an authenticated semantic-pack view with an external executable owner. */
bool module_is_authenticated_executable_owner(const VJModule* module) noexcept;
// Compiler registry identity, backed by exact source or an admitted own-source digest.
const char* module_compiler_intrinsic_owner(const VJModule* module);

/**
 * @brief Get the loader-owned semantic symbols for a finalized semantic-ready module.
 *
 * Returns NULL for loading, errored, or pre-finalize modules.
 */
void* module_get_semantic_symbols_for_reuse(const VJModule* module);
SymbolTable* module_get_semantic_symbols_for_reuse_typed(const VJModule* module);

/**
 * @brief Whether a module has reached the finalized loader-owned IR reuse state.
 *
 * This is stricter than semantic reuse: later IR/module collection also requires
 * the canonical IR-visible symbol table that backs exported/global lookup during
 * IR build.
 */
bool module_is_ready_for_ir_reuse(const VJModule* module);

/**
 * @brief Get the loader-owned AST for a finalized IR-ready module.
 *
 * Returns NULL for loading, errored, pre-finalize modules, or finalized modules
 * that still lack the IR-visible symbol table.
 */
ASTProgram* module_get_ast_for_reuse(const VJModule* module);

/**
 * @brief Get the loader-owned IR symbol table for a finalized-ready reuse module.
 *
 * Returns NULL for loading, errored, or pre-finalize modules.
 */
void* module_get_ir_symbol_table_for_reuse(const VJModule* module);

/**
 * @brief Get the canonical loader-owned module error for an errored cache entry.
 *
 * Returns NULL unless the module itself is currently in MODULE_STATUS_ERROR.
 */
const char* module_get_loader_owned_error(const VJModule* module);

/**
 * @brief Resolve a module symbol through the canonical loader-owned ready/error lane.
 *
 * This prefers the loader-owned ready module for later member/scope/type lookup and
 * surfaces the canonical loader-owned error when the symbol path resolves to an errored
 * cache owner. Raw attached module pointers are only reused when they still match the
 * canonical symbol path and already satisfy the finalized semantic-ready contract.
 *
 * @param loader Module loader that owns canonical cache identity.
 * @param module_sym Imported module symbol being resolved.
 * @param from_path Source path of the importing module for relative resolution.
 * @param loader_error_out Optional canonical loader-owned error on failure.
 * @return Finalized semantic-ready module owner, or NULL when the symbol is unresolved/errored.
 */
VJModule* module_loader_resolve_symbol_owner(VJModuleLoader* loader, const Symbol* module_sym,
                                             const char* from_path,
                                             const char** loader_error_out);

/**
 * @brief Resolve an imported function/value/type symbol through its canonical loader-owned module.
 *
 * This prefers the loader-owned ready module recovered from the symbol's recorded module path
 * and only returns modules that already satisfy the finalized semantic-ready contract.
 *
 * @param loader Module loader that owns canonical cache identity.
 * @param imported_sym Imported non-module symbol whose owner module should be recovered.
 * @param from_path Source path of the importing module for relative resolution.
 * @param loader_error_out Optional canonical loader-owned error on failure.
 * @return Finalized semantic-ready owner module, or NULL when the owner is unresolved/errored.
 */
VJModule* module_loader_resolve_imported_symbol_owner(VJModuleLoader* loader,
                                                      const Symbol* imported_sym,
                                                      const char* from_path,
                                                      const char** loader_error_out);

/**
 * @brief Get the last error message
 */
const char* module_loader_get_error(VJModuleLoader* loader);

// ============================================================================
// Module Resolution API
// ============================================================================

/**
 * @brief Resolve a module path to an absolute path
 * @param config Resolver configuration
 * @param module_path The module path to resolve
 * @param from_path Path of the importing module (for relative resolution)
 * @param out_path Buffer to write resolved path
 * @param out_path_size Size of output buffer
 * @return true if resolved successfully, false otherwise
 */
class VjPackageResolutionSession;
struct VjResolutionInputs;
bool module_loader_resolution_inputs(const VJModuleLoader* loader, VjResolutionInputs& output);
int module_loader_nearest_manifest(const VJModuleLoader* loader,
                                  const char* canonical_source, std::string& root,
                                  std::shared_ptr<const VjPackageManifest>& manifest);
// Compiler-generation identity for a module, its source and checked static edges.
bool module_loader_checked_context_identity(const VJModuleLoader* loader, const VJModule* module,
                                  std::string& identity, std::string& error);
// One private DAG traversal for a sealing batch; outputs publish atomically.
bool module_loader_checked_context_identities(const VJModuleLoader* loader,
                                  std::span<const VJModule* const> modules,
                                  std::vector<std::string>& identities, std::string& error);
bool module_resolve_path(const VJModuleResolverConfig* config,
                         const char* module_path, const char* from_path,
                         char* out_path, size_t out_path_size,
                         VjPackageResolutionSession* package_session = nullptr);

/**
 * @brief Check if a module path is a standard library module
 */
bool module_is_stdlib(const char* module_path);

/**
 * @brief Check if a module path is relative
 */
bool module_is_relative_path(const char* module_path);

// ============================================================================
// Module API
// ============================================================================

/**
 * @brief Create a new empty module
 */
VJModule* module_create(Arena* arena, const char* name, size_t name_len,
                        const char* path, size_t path_len);

/**
 * @brief Free a module
 */
void module_free(VJModule* module);

/**
 * @brief Add an import declaration to a module
 */
void module_add_import(VJModule* module, VJImportDecl* import, Arena* arena);

/**
 * @brief Add an export declaration to a module
 */
void module_add_export(VJModule* module, VJExportDecl* export_decl, Arena* arena);

/**
 * @brief Look up an exported symbol by name
 */
VJModuleSymbol* module_get_symbol(VJModule* module, const char* name, size_t name_len);

/**
 * @brief Build the exported symbols table from export declarations
 */
bool module_build_symbol_table(VJModule* module, Arena* arena);

// Publish one checked export surface for an entry or imported source analyzer.
// The analyzer owns its table until the source loader transfers it.
bool module_check_source_exports(SemanticAnalyzer* analyzer, ASTProgram* program,
                                 const char** error);


// ============================================================================
// Module Cache API
// ============================================================================

/**
 * @brief Create a new module cache
 */
VJModuleCache* module_cache_create(Arena* arena);

/**
 * @brief Free a module cache
 */
void module_cache_free(VJModuleCache* cache);

/**
 * @brief Add a module to the cache
 */
void module_cache_add(VJModuleCache* cache, VJModule* module);

// Index an externally retained, completely checked module without mutating it.
// The caller keeps its source owner alive until this cache is destroyed.
bool module_cache_borrow_checked(VJModuleCache* cache, const VJModule* module);

/**
 * @brief Get a module from the cache
 */
VJModule* module_cache_get(VJModuleCache* cache, const char* resolved_path);

/**
 * @brief Clear the module cache
 */
void module_cache_clear(VJModuleCache* cache);

// ============================================================================
// Import/Export Parsing
// ============================================================================

// ============================================================================
// Import/Export Creation Helpers
// ============================================================================

/**
 * @brief Create an import specifier
 */
VJImportSpecifier* import_specifier_create(Arena* arena, const char* name, size_t name_len,
                                           const char* alias, size_t alias_len);

/**
 * @brief Create an import declaration
 */
VJImportDecl* import_decl_create(Arena* arena, VJImportKind kind,
                                  const char* module_path, size_t module_path_len,
                                  Location loc);

/**
 * @brief Create an export specifier
 */
VJExportSpecifier* export_specifier_create(Arena* arena, const char* name, size_t name_len,
                                           const char* alias, size_t alias_len);

/**
 * @brief Create an export declaration for named exports
 */
VJExportDecl* export_decl_named_create(Arena* arena, VJExportSpecifier* specs,
                                        size_t spec_count, Location loc);

/**
 * @brief Create an export declaration for a declaration
 */
VJExportDecl* export_decl_declaration_create(Arena* arena, ASTDecl* decl, Location loc);

/**
 * @brief Create an export declaration for re-exports
 */
VJExportDecl* export_decl_reexport_create(Arena* arena, const char* from_module,
                                          size_t from_module_len, const char* alias,
                                          size_t alias_len, Location loc);

// ============================================================================
// Debug/Printing
// ============================================================================

/**
 * @brief Print module information
 */
void module_print(const VJModule* module);

/**
 * @brief Print import declaration
 */
void module_print_import(const VJImportDecl* import);

/**
 * @brief Print export declaration
 */
void module_print_export(const VJExportDecl* export_decl);

#endif // VJ_MODULE_H
