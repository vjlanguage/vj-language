/**
 * @file devirt.h
 * @brief Devirtualization optimization for VJ Language
 *
 * Devirtualization converts virtual/dynamic method calls into direct static
 * calls when the concrete type can be determined at compile time. This enables
 * further optimizations like inlining and eliminates vtable lookup overhead.
 *
 * Techniques implemented:
 * - Class Hierarchy Analysis (CHA): Identifies monomorphic call sites
 * - Type propagation: Tracks concrete types through the IR
 * - Receiver type analysis: Determines type from allocation sites
 * - Speculative devirtualization: Guards for common cases
 */

#ifndef VJ_DEVIRT_HPP
#define VJ_DEVIRT_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// Forward declarations
struct IRModule;
struct IRFunction;
struct IRBasicBlock;
struct IRInstruction;
struct IRValue;

// ============================================================================
// Type Hierarchy
// ============================================================================

/**
 * @brief Type information for devirtualization
 */
struct TypeInfo {
    const char* name;           /**< Type name */
    uint32_t id;                /**< Unique type ID */
    struct TypeInfo* parent;    /**< Parent type (NULL for root) */
    struct TypeInfo** children; /**< Child types */
    size_t child_count;         /**< Number of children */
    size_t child_capacity;      /**< Capacity for children array */
    bool is_final;              /**< No subclasses allowed */
    bool is_abstract;           /**< Cannot be instantiated */
};

/**
 * @brief Class hierarchy for devirtualization analysis
 */
struct ClassHierarchy {
    TypeInfo** types;           /**< All types in hierarchy */
    size_t type_count;          /**< Number of types */
    size_t type_capacity;       /**< Capacity for types array */
    TypeInfo* root;             /**< Root type (Object) */
};

// ============================================================================
// Method Resolution
// ============================================================================

/**
 * @brief Method binding information
 */
struct MethodBinding {
    const char* name;           /**< Method name */
    const char* signature;      /**< Method signature */
    TypeInfo* declaring_type;   /**< Type that declares this method */
    TypeInfo* receiver_type;    /**< Concrete receiver type (if known) */
    struct IRFunction* target;  /**< Resolved target function */
    struct IRValue* target_value; /**< Resolved IR function value */
    bool is_virtual;            /**< Requires virtual dispatch */
    bool is_final;              /**< Cannot be overridden */
    bool is_interface;          /**< Interface method */
};

/**
 * @brief Call site information for devirtualization
 */
struct CallSite {
    struct IRInstruction* call_instr;  /**< The call instruction */
    struct IRBasicBlock* block;        /**< Containing basic block */
    struct IRFunction* caller;         /**< Containing function */
    MethodBinding* binding;            /**< Method binding info */
    TypeInfo* static_type;             /**< Static (declared) type */
    TypeInfo* inferred_type;           /**< Inferred concrete type */
    bool can_devirtualize;             /**< Safe to devirtualize */
    bool needs_guard;                  /**< Requires type guard */
};

// ============================================================================
// Devirtualization Configuration
// ============================================================================

/**
 * @brief Configuration for devirtualization pass
 */
struct DevirtConfig {
    bool enable_cha;            /**< Use Class Hierarchy Analysis */
    bool enable_type_prop;      /**< Enable type propagation */
    bool enable_speculative;    /**< Enable speculative devirtualization */
    bool enable_interface;      /**< Devirtualize interface calls */
    uint32_t max_targets;       /**< Max targets for speculative devirt */
    uint32_t min_frequency;     /**< Min call frequency for speculation */
    bool verify_transforms;     /**< Verify transformations */
};

/**
 * @brief Statistics from devirtualization pass
 */
struct DevirtStats {
    uint32_t virtual_calls_found;      /**< Total virtual calls analyzed */
    uint32_t calls_devirtualized;      /**< Calls converted to direct */
    uint32_t cha_devirtualizations;    /**< Via class hierarchy analysis */
    uint32_t type_prop_devirts;        /**< Via type propagation */
    uint32_t speculative_devirts;      /**< Speculative devirtualizations */
    uint32_t guards_inserted;          /**< Type guards added */
    uint32_t interface_devirts;        /**< Interface calls devirtualized */
    uint32_t failed_no_type_info;      /**< Failed: missing type info */
    uint32_t failed_multiple_targets;  /**< Failed: multiple possible targets */
};

// ============================================================================
// Devirtualization Context
// ============================================================================

/**
 * @brief Context for devirtualization analysis
 */
struct DevirtContext {
    ClassHierarchy* hierarchy;  /**< Class hierarchy */
    CallSite** call_sites;      /**< All virtual call sites */
    size_t call_site_count;     /**< Number of call sites */
    size_t call_site_capacity;  /**< Capacity for call sites */
    DevirtConfig config;        /**< Configuration */
    DevirtStats stats;          /**< Statistics */
};

// ============================================================================
// Class Hierarchy API
// ============================================================================

/**
 * @brief Create a new class hierarchy
 * @return New class hierarchy or NULL on failure
 */
ClassHierarchy* class_hierarchy_create(void);

/**
 * @brief Destroy a class hierarchy
 * @param hierarchy Hierarchy to destroy
 */
void class_hierarchy_destroy(ClassHierarchy* hierarchy);

/**
 * @brief Add a type to the hierarchy
 * @param hierarchy Class hierarchy
 * @param name Type name
 * @param parent Parent type (NULL for root)
 * @return New type info or NULL on failure
 */
TypeInfo* class_hierarchy_add_type(ClassHierarchy* hierarchy,
                                   const char* name,
                                   TypeInfo* parent);

/**
 * @brief Find a type by name
 * @param hierarchy Class hierarchy
 * @param name Type name to find
 * @return Type info or NULL if not found
 */
TypeInfo* class_hierarchy_find_type(ClassHierarchy* hierarchy,
                                    const char* name);

/**
 * @brief Check if a type is a subtype of another
 * @param subtype Potential subtype
 * @param supertype Potential supertype
 * @return true if subtype is a subtype of supertype
 */
bool type_is_subtype_of(const TypeInfo* subtype, const TypeInfo* supertype);

/**
 * @brief Check if a type has a single concrete implementation
 * @param type Type to check
 * @return true if only one concrete implementation exists
 */
bool type_is_monomorphic(const TypeInfo* type);

/**
 * @brief Get all concrete subtypes of a type
 * @param type Base type
 * @param out_subtypes Array to fill with subtypes
 * @param max_count Maximum number to return
 * @return Number of subtypes found
 */
size_t type_get_concrete_subtypes(const TypeInfo* type,
                                  TypeInfo** out_subtypes,
                                  size_t max_count);

// ============================================================================
// Devirtualization API
// ============================================================================

/**
 * @brief Create devirtualization context
 * @param config Configuration (NULL for defaults)
 * @return New context or NULL on failure
 */
DevirtContext* devirt_context_create(const DevirtConfig* config);

/**
 * @brief Destroy devirtualization context
 * @param ctx Context to destroy
 */
void devirt_context_destroy(DevirtContext* ctx);

/**
 * @brief Get default configuration
 * @return Default devirtualization config
 */
DevirtConfig devirt_default_config(void);

/**
 * @brief Build class hierarchy from IR module
 * @param ctx Devirtualization context
 * @param module IR module
 * @return true on success
 */
bool devirt_build_hierarchy(DevirtContext* ctx, struct IRModule* module);

/**
 * @brief Find all virtual call sites in a function
 * @param ctx Devirtualization context
 * @param func Function to analyze
 * @return Number of call sites found
 */
size_t devirt_find_call_sites(DevirtContext* ctx, struct IRFunction* func);

/**
 * @brief Analyze a call site for devirtualization
 * @param ctx Devirtualization context
 * @param site Call site to analyze
 * @return true if call site can be devirtualized
 */
bool devirt_analyze_call_site(DevirtContext* ctx, CallSite* site);

/**
 * @brief Perform Class Hierarchy Analysis on a call site
 * @param ctx Devirtualization context
 * @param site Call site to analyze
 * @return true if CHA can resolve the target
 */
bool devirt_cha_analyze(DevirtContext* ctx, CallSite* site);

/**
 * @brief Propagate type information through the function
 * @param ctx Devirtualization context
 * @param func Function to analyze
 * @return true if any types were refined
 */
bool devirt_propagate_types(DevirtContext* ctx, struct IRFunction* func);

/**
 * @brief Devirtualize a single call site
 * @param ctx Devirtualization context
 * @param site Call site to devirtualize
 * @return true if devirtualization succeeded
 */
bool devirt_transform_call_site(DevirtContext* ctx, CallSite* site);

/**
 * @brief Insert a type guard for speculative devirtualization
 * @param ctx Devirtualization context
 * @param site Call site to guard
 * @param expected_type Expected type for the guard
 * @return true if guard was inserted
 */
bool devirt_insert_guard(DevirtContext* ctx, CallSite* site,
                         TypeInfo* expected_type);

/**
 * @brief Run devirtualization on an entire module
 * @param ctx Devirtualization context
 * @param module IR module to optimize
 * @return Number of calls devirtualized
 */
size_t devirt_optimize_module(DevirtContext* ctx, struct IRModule* module);

/**
 * @brief Run devirtualization on a single function
 * @param ctx Devirtualization context
 * @param func Function to optimize
 * @return Number of calls devirtualized
 */
size_t devirt_optimize_function(DevirtContext* ctx, struct IRFunction* func);

/**
 * @brief Get devirtualization statistics
 * @param ctx Devirtualization context
 * @return Pointer to statistics
 */
const DevirtStats* devirt_get_stats(const DevirtContext* ctx);

/**
 * @brief Reset devirtualization statistics
 * @param ctx Devirtualization context
 */
void devirt_reset_stats(DevirtContext* ctx);

/**
 * @brief Print devirtualization report
 * @param ctx Devirtualization context
 * @param out Output file
 */
void devirt_print_report(const DevirtContext* ctx, FILE* out);

// ============================================================================
// Standalone Pass Entry Point
// ============================================================================

/**
 * @brief Run devirtualization pass on a module
 * @param module IR module
 * @return Number of transformations applied
 */
size_t devirtualization_pass(struct IRModule* module);

#endif /* VJ_DEVIRT_H */
