/**
 * @file pgo.hpp
 * @brief VJ Language Profile-Guided Optimization
 * 
 * This module provides profile collection and usage for optimization decisions:
 * - Branch frequency profiling
 * - Type feedback collection
 * - Call site profiling
 * - Hot path detection
 * - Profile persistence (save/load)
 * 
 * Profile data is collected during execution and used by:
 * - Inliner (call frequency, callee size)
 * - Devirtualization (receiver type feedback)
 * - Branch prediction (taken/not-taken counts)
 * - Loop optimization (iteration counts)
 * - Speculative optimizations (type guards)
 */

#ifndef VJ_PGO_HPP
#define VJ_PGO_HPP

#include "vj/bytecode.hpp"
#include "vj/value.hpp"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

// ============================================================================
// Configuration
// ============================================================================

/** Maximum tracked types per call site */
#ifdef __cplusplus
inline constexpr size_t VJ_PGO_MAX_TYPES = 4;

/** Maximum tracked branch targets */
inline constexpr size_t VJ_PGO_MAX_BRANCH_TARGETS = 8;

/** Maximum call sites per function */
inline constexpr size_t VJ_PGO_MAX_CALL_SITES = 64;

/** Maximum branch sites per function */
inline constexpr size_t VJ_PGO_MAX_BRANCH_SITES = 128;

/** Profile format version */
inline constexpr size_t VJ_PGO_VERSION = 1;
#else
#define VJ_PGO_MAX_TYPES            4

/** Maximum tracked branch targets */
#define VJ_PGO_MAX_BRANCH_TARGETS   8

/** Maximum call sites per function */
#define VJ_PGO_MAX_CALL_SITES       64

/** Maximum branch sites per function */
#define VJ_PGO_MAX_BRANCH_SITES     128

/** Profile format version */
#define VJ_PGO_VERSION              1
#endif

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjProfileManager;
struct VjModuleProfile;
struct VjFunctionProfile;
struct VjTypeProfile;
struct VjBranchProfile;
struct VjCallSiteProfile;
struct VjLoopProfile;
struct VjValueProfile;

// ============================================================================
// Type Profile
// ============================================================================

/**
 * Single observed type entry.
 */
struct VjTypeEntry {
    uint32_t type_id;          // Type identifier (VjValueType or shape ID)
    uint32_t count;            // Times this type was observed
    uint8_t type_kind;         // VJ_VALUE_TYPE_* for primitives
    uint8_t is_shape;          // Whether type_id is a shape ID
};

/**
 * Type profile for a single location (call site, property access, etc.).
 */
struct VjTypeProfile {
    uint32_t bytecode_offset;  // Location in bytecode
    uint32_t total_count;      // Total observations
    
    // Observed types (most common first)
    VjTypeEntry types[VJ_PGO_MAX_TYPES];
    uint8_t type_count;        // Number of distinct types seen
    
    // Profile state
    uint8_t state;             // See VjProfileState below
    uint8_t stability;         // How stable is the type distribution
};

/**
 * Profile state for type profiles.
 */
enum VjProfileState {
    VJ_PROFILE_UNINITIALIZED = 0,  // No data collected
    VJ_PROFILE_MONOMORPHIC,        // Single type seen
    VJ_PROFILE_POLYMORPHIC,        // 2-4 types seen
    VJ_PROFILE_MEGAMORPHIC,        // Too many types
    VJ_PROFILE_UNSTABLE            // Type distribution changing
};

// ============================================================================
// Branch Profile
// ============================================================================

/**
 * Branch profile for conditional jumps.
 */
struct VjBranchProfile {
    uint32_t bytecode_offset;  // Location of branch instruction
    
    // Branch counts
    uint64_t taken_count;      // Times branch was taken
    uint64_t not_taken_count;  // Times branch was not taken
    
    // Computed probability (cached)
    float taken_probability;   // 0.0 to 1.0
    
    // Special cases
    uint8_t is_loop_branch;    // Is this a loop back-edge?
    uint8_t is_exception;      // Is this an exception check?
    uint8_t is_type_check;     // Is this a type guard?
};

// ============================================================================
// Call Site Profile
// ============================================================================

/**
 * Call site profile for function calls.
 */
struct VjCallSiteProfile {
    uint32_t bytecode_offset;  // Location of call instruction
    
    // Call counts
    uint64_t call_count;       // Total calls
    uint64_t inline_count;     // Times callee was inlined (if optimized)
    
    // Receiver type profile (for method calls)
    VjTypeProfile receiver_types;
    
    // Callee profile (for virtual/dynamic calls)
    struct VjCalleeProfile {
        uint32_t func_idx;     // Called function index
        uint32_t call_count;   // Times this function was called
    } callees[VJ_PGO_MAX_TYPES];
    uint8_t callee_count;      // Number of distinct callees
    
    // Call characteristics
    uint8_t is_virtual;        // Virtual/dynamic call
    uint8_t is_recursive;      // Recursive call
    uint8_t is_hot;            // High-frequency call site
};

// ============================================================================
// Loop Profile
// ============================================================================

/**
 * Loop profile for loop optimization decisions.
 */
struct VjLoopProfile {
    uint32_t loop_header_offset;  // Bytecode offset of loop header
    uint32_t loop_end_offset;     // Bytecode offset of loop end
    
    // Iteration statistics
    uint64_t total_iterations;    // Total iterations across all invocations
    uint64_t invocation_count;    // Number of times loop was entered
    uint32_t max_iterations;      // Maximum iterations in single invocation
    uint32_t min_iterations;      // Minimum iterations
    float avg_iterations;         // Average iterations
    
    // Trip count hints
    uint8_t is_counted;           // Has known trip count
    uint8_t is_infinite;          // Potential infinite loop
    uint8_t is_short;             // Usually < 16 iterations
    uint8_t unroll_factor;        // Suggested unroll factor
    
    // Nested loop depth
    uint8_t nest_depth;           // 1 = outermost
    uint8_t inner_count;          // Number of inner loops
};

// ============================================================================
// Value Profile
// ============================================================================

/**
 * Value profile for runtime values (constants, ranges).
 */
struct VjValueProfile {
    uint32_t bytecode_offset;  // Location in bytecode
    
    // Value statistics (for numeric values)
    int64_t min_value;         // Minimum observed value
    int64_t max_value;         // Maximum observed value
    double sum;                // Sum of values (for average)
    uint64_t sample_count;     // Number of samples
    
    // Common values (for constant propagation)
    struct VjCommonValueProfile {
        int64_t value;         // Observed value
        uint32_t count;        // Times seen
    } common_values[4];
    uint8_t common_count;      // Number of tracked common values
    
    // Value characteristics
    uint8_t is_constant;       // Always same value
    uint8_t is_small_range;    // Within small range
    uint8_t is_power_of_two;   // Always power of 2
    uint8_t is_positive;       // Always >= 0
};

// ============================================================================
// Function Profile
// ============================================================================

/**
 * Complete profile for a single function.
 */
struct VjFunctionProfile {
    BCModule* module;           // Containing module
    uint32_t func_idx;          // Function index
    
    // Execution counts
    uint64_t invocation_count;  // Total invocations
    uint64_t execution_time_ns; // Estimated execution time
    
    // Call site profiles
    VjCallSiteProfile* call_sites;
    size_t call_site_count;
    size_t call_site_capacity;
    
    // Branch profiles
    VjBranchProfile* branches;
    size_t branch_count;
    size_t branch_capacity;
    
    // Loop profiles
    VjLoopProfile* loops;
    size_t loop_count;
    size_t loop_capacity;
    
    // Type profiles (for local variables, parameters)
    VjTypeProfile* type_profiles;
    size_t type_profile_count;
    size_t type_profile_capacity;
    
    // Value profiles
    VjValueProfile* value_profiles;
    size_t value_profile_count;
    size_t value_profile_capacity;
    
    // Function characteristics
    uint8_t is_hot;             // High invocation count
    uint8_t is_leaf;            // No calls to other functions
    uint8_t is_recursive;       // Contains recursive calls
    uint8_t is_small;           // Small bytecode size
    
    // Profile validity
    uint64_t version;           // Profile version
    uint64_t timestamp;         // Last update timestamp
    bool is_valid;              // Profile is valid/usable
};

// ============================================================================
// Module Profile
// ============================================================================

/**
 * Profile for an entire module.
 */
struct VjModuleProfile {
    BCModule* module;           // Associated module
    char* module_path;          // Module file path (for persistence)
    
    // Function profiles
    VjFunctionProfile** functions;
    size_t function_count;
    size_t function_capacity;
    
    // Module-level statistics
    uint64_t total_invocations;
    uint64_t total_branches;
    uint64_t total_calls;
    
    // Profile metadata
    uint32_t version;           // Profile version
    uint64_t created_time;      // When profile was created
    uint64_t modified_time;     // Last modification
    
    // Hash for invalidation
    uint64_t source_hash;       // Hash of source for validation
};

// ============================================================================
// Profile Manager
// ============================================================================

/**
 * Profile manager configuration.
 */
struct VjProfileConfig {
    bool enable_type_profiling;    // Collect type profiles
    bool enable_branch_profiling;  // Collect branch profiles
    bool enable_call_profiling;    // Collect call site profiles
    bool enable_loop_profiling;    // Collect loop profiles
    bool enable_value_profiling;   // Collect value profiles
    
    uint32_t sample_rate;          // 1 = every invocation, N = every Nth
    size_t max_profiles;           // Maximum profiles to keep
    
    bool enable_persistence;       // Save/load profiles to disk
    const char* profile_dir;       // Directory for profile files
};

/**
 * Profile manager for all modules.
 */
struct VjProfileManager {
    VjProfileConfig config;     // Configuration
    
    // Module profiles
    VjModuleProfile** modules;
    size_t module_count;
    size_t module_capacity;
    
    // Active profiling state
    bool is_collecting;         // Currently collecting profiles
    uint64_t sample_counter;    // For sampling
    
    // Statistics
    struct VjProfileStats {
        uint64_t type_samples;
        uint64_t branch_samples;
        uint64_t call_samples;
        uint64_t loop_samples;
        uint64_t value_samples;
        uint64_t profiles_saved;
        uint64_t profiles_loaded;
    } stats;
};

// ============================================================================
// Profile Manager Lifecycle
// ============================================================================

/**
 * Create profile manager with default configuration.
 */
VjProfileManager* vj_profile_manager_create(void);

/**
 * Create profile manager with custom configuration.
 */
VjProfileManager* vj_profile_manager_create_with_config(VjProfileConfig* config);

/**
 * Destroy profile manager.
 */
void vj_profile_manager_destroy(VjProfileManager* mgr);

/**
 * Start profile collection.
 */
void vj_profile_start_collection(VjProfileManager* mgr);

/**
 * Stop profile collection.
 */
void vj_profile_stop_collection(VjProfileManager* mgr);

// ============================================================================
// Profile Access
// ============================================================================

/**
 * Get or create profile for a module.
 */
VjModuleProfile* vj_profile_get_module(VjProfileManager* mgr, BCModule* module);

/**
 * Get or create profile for a function.
 */
VjFunctionProfile* vj_profile_get_function(VjProfileManager* mgr, 
                                            BCModule* module, uint32_t func_idx);

/**
 * Get call site profile at offset.
 */
VjCallSiteProfile* vj_profile_get_call_site(VjFunctionProfile* profile,
                                             uint32_t bytecode_offset);

/**
 * Get branch profile at offset.
 */
VjBranchProfile* vj_profile_get_branch(VjFunctionProfile* profile,
                                        uint32_t bytecode_offset);

/**
 * Get loop profile for a loop.
 */
VjLoopProfile* vj_profile_get_loop(VjFunctionProfile* profile,
                                    uint32_t loop_header_offset);

/**
 * Get type profile at offset.
 */
VjTypeProfile* vj_profile_get_type(VjFunctionProfile* profile,
                                    uint32_t bytecode_offset);

// ============================================================================
// Profile Recording
// ============================================================================

/**
 * Record function invocation.
 */
void vj_profile_record_invocation(VjProfileManager* mgr, BCModule* module,
                                   uint32_t func_idx);

/**
 * Record branch outcome.
 */
void vj_profile_record_branch(VjProfileManager* mgr, BCModule* module,
                               uint32_t func_idx, uint32_t offset, bool taken);

/**
 * Record call at call site.
 */
void vj_profile_record_call(VjProfileManager* mgr, BCModule* module,
                             uint32_t func_idx, uint32_t offset,
                             uint32_t callee_idx);

/**
 * Record observed type.
 */
void vj_profile_record_type(VjProfileManager* mgr, BCModule* module,
                             uint32_t func_idx, uint32_t offset,
                             uint32_t type_id, uint8_t type_kind);

/**
 * Record loop iteration.
 */
void vj_profile_record_loop_iteration(VjProfileManager* mgr, BCModule* module,
                                       uint32_t func_idx, uint32_t loop_offset);

/**
 * Record loop entry.
 */
void vj_profile_record_loop_entry(VjProfileManager* mgr, BCModule* module,
                                   uint32_t func_idx, uint32_t loop_offset);

/**
 * Record loop exit with iteration count.
 */
void vj_profile_record_loop_exit(VjProfileManager* mgr, BCModule* module,
                                  uint32_t func_idx, uint32_t loop_offset,
                                  uint32_t iterations);

/**
 * Record value observation.
 */
void vj_profile_record_value(VjProfileManager* mgr, BCModule* module,
                              uint32_t func_idx, uint32_t offset, int64_t value);

// ============================================================================
// Profile Queries (for optimization decisions)
// ============================================================================

/**
 * Get branch taken probability.
 * Returns value between 0.0 and 1.0, or -1.0 if unknown.
 */
float vj_profile_branch_probability(VjFunctionProfile* profile,
                                     uint32_t bytecode_offset);

/**
 * Get call frequency for a call site.
 */
uint64_t vj_profile_call_frequency(VjFunctionProfile* profile,
                                    uint32_t bytecode_offset);

/**
 * Check if call site is monomorphic (single callee).
 */
bool vj_profile_is_monomorphic_call(VjFunctionProfile* profile,
                                     uint32_t bytecode_offset,
                                     uint32_t* out_callee_idx);

/**
 * Get dominant type at location.
 * Returns type_id of most common type, or 0 if unknown.
 */
uint32_t vj_profile_dominant_type(VjFunctionProfile* profile,
                                   uint32_t bytecode_offset,
                                   float* out_confidence);

/**
 * Check if value is constant at location.
 */
bool vj_profile_is_constant(VjFunctionProfile* profile,
                             uint32_t bytecode_offset,
                             int64_t* out_value);

/**
 * Get average loop iteration count.
 */
float vj_profile_avg_loop_iterations(VjFunctionProfile* profile,
                                      uint32_t loop_offset);

/**
 * Determine if function is hot (should be optimized).
 */
bool vj_profile_is_hot_function(VjFunctionProfile* profile,
                                 uint64_t threshold);

/**
 * Get inlining score for call site.
 * Higher score = better inlining candidate.
 */
int32_t vj_profile_inlining_score(VjFunctionProfile* profile,
                                   uint32_t call_offset,
                                   uint32_t callee_bytecode_size);

// ============================================================================
// Profile Persistence
// ============================================================================

/**
 * Save all profiles to disk.
 */
bool vj_profile_save_all(VjProfileManager* mgr);

/**
 * Save profile for a specific module.
 */
bool vj_profile_save_module(VjProfileManager* mgr, VjModuleProfile* profile);

/**
 * Load profile for a module.
 */
VjModuleProfile* vj_profile_load_module(VjProfileManager* mgr,
                                         const char* module_path);

/**
 * Load all available profiles.
 */
bool vj_profile_load_all(VjProfileManager* mgr);

/**
 * Export profile to file (human-readable or JSON).
 */
bool vj_profile_export(VjModuleProfile* profile, FILE* output, bool json);

/**
 * Merge two profiles (for combining training runs).
 */
VjModuleProfile* vj_profile_merge(VjModuleProfile* a, VjModuleProfile* b);

// ============================================================================
// Profile Utilities
// ============================================================================

/**
 * Clear all profiles.
 */
void vj_profile_clear_all(VjProfileManager* mgr);

/**
 * Clear profile for a module.
 */
void vj_profile_clear_module(VjProfileManager* mgr, BCModule* module);

/**
 * Validate profile against current bytecode.
 * Returns false if profile is stale.
 */
bool vj_profile_validate(VjModuleProfile* profile, BCModule* module);

/**
 * Print profile summary.
 */
void vj_profile_print_summary(VjProfileManager* mgr, FILE* output);

/**
 * Print function profile details.
 */
void vj_profile_print_function(VjFunctionProfile* profile, FILE* output);

/**
 * Get default profile configuration.
 */
VjProfileConfig vj_profile_default_config(void);

#endif /* VJ_PGO_H */
