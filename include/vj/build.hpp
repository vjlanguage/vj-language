/**
 * @file build.h
 * @brief VJ Language Build System
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * Build system for VJ projects supporting:
 * - Incremental compilation
 * - Multiple build targets (debug/release)
 * - Build caching
 * - Parallel compilation
 * - Build scripts and hooks
 * - Build optimization
 */

#ifndef VJ_BUILD_HPP
#define VJ_BUILD_HPP

#include "vj/arena.hpp"
#include "vj/hashtable.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VJBuildConfig;
struct VJBuildTarget;
struct VJBuildCache;
struct VJBuildSystem;
struct VJBuildTask;
struct VJBuildGraph;
struct VJBuildHook;
struct VJBuildScript;
struct VJSourceFile;
struct VJBuildResult;

// ============================================================================
// Build Target Types
// ============================================================================

/**
 * @brief Build target type
 */
enum VJBuildTargetType {
    BUILD_TARGET_DEBUG,       // Debug build with symbols
    BUILD_TARGET_RELEASE,     // Optimized release build
    BUILD_TARGET_PROFILE,     // Profile build with instrumentation
    BUILD_TARGET_TEST,        // Test build
    BUILD_TARGET_CUSTOM       // Custom target
};

/**
 * @brief Output type
 */
enum VJOutputType {
    OUTPUT_EXECUTABLE,        // Standalone executable
    OUTPUT_LIBRARY,           // Static library
    OUTPUT_SHARED_LIBRARY,    // Dynamic/shared library
    OUTPUT_OBJECT,            // Object files only
    OUTPUT_BYTECODE           // VM bytecode
};

/**
 * @brief Optimization level
 */
enum VJOptLevel {
    OPT_NONE = 0,            // No optimization (O0)
    OPT_BASIC = 1,           // Basic optimization (O1)
    OPT_STANDARD = 2,        // Standard optimization (O2)
    OPT_AGGRESSIVE = 3,      // Aggressive optimization (O3)
    OPT_SIZE = 4,            // Optimize for size (Os)
    OPT_FAST = 5             // Optimize for speed (Ofast)
};

// ============================================================================
// Build Configuration
// ============================================================================

/**
 * @brief Compiler options
 */
struct VJCompilerOptions {
    VJOptLevel opt_level;           // Optimization level
    bool debug_info;                // Include debug information
    bool warnings_as_errors;        // Treat warnings as errors
    bool strict_mode;               // Enable strict type checking
    bool enable_assertions;         // Enable runtime assertions
    bool inline_functions;          // Enable function inlining
    bool dead_code_elimination;     // Remove unused code
    bool constant_folding;          // Fold constant expressions
    bool loop_unrolling;            // Unroll loops
    bool vectorization;             // Enable SIMD vectorization
    const char** defines;           // Preprocessor defines
    size_t define_count;
    const char** include_paths;     // Additional include paths
    size_t include_path_count;
};

/**
 * @brief Linker options
 */
struct VJLinkerOptions {
    const char** library_paths;     // Library search paths
    size_t library_path_count;
    const char** libraries;         // Libraries to link
    size_t library_count;
    const char* entry_point;        // Entry point function
    bool strip_symbols;             // Strip debug symbols
    bool link_static;               // Static linking
    bool position_independent;      // Generate PIC/PIE
};

/**
 * @brief Build target configuration
 */
struct VJBuildTarget {
    const char* name;               // Target name
    VJBuildTargetType type;         // Target type (debug/release/etc)
    VJOutputType output_type;       // Output type
    const char* output_path;        // Output directory
    const char* output_name;        // Output file name
    VJCompilerOptions compiler;     // Compiler options
    VJLinkerOptions linker;         // Linker options
    const char** source_patterns;   // Source file patterns
    size_t source_pattern_count;
    const char** exclude_patterns;  // Excluded patterns
    size_t exclude_pattern_count;
    VJBuildTarget* inherits;        // Inherit from another target
};

/**
 * @brief Build configuration (vj.build.json)
 * 
 * Supports a simplified package.json-like format:
 *   {
 *     "name": "my-app",
 *     "version": "1.0.0",
 *     "description": "My VJ application",
 *     "main": "main.vj",
 *     "scripts": { "test": "vj test", "bench": "vj bench" },
 *     "targets": { "linux-x64": {}, "windows-x64": {} },
 *     "build": { "outDir": "build", "optimize": 2 }
 *   }
 */
struct VJBuildConfig {
    const char* project_name;       // Project name
    const char* version;            // Project version
    const char* description;        // Project description
    const char* main_file;          // Main entry point (e.g. "main.vj")
    const char* source_dir;         // Source directory
    const char* build_dir;          // Build output directory
    const char* cache_dir;          // Cache directory
    VJBuildTarget* targets;         // Build targets
    size_t target_count;
    VJBuildTarget* default_target;  // Default target
    const char** pre_build_scripts; // Pre-build scripts
    size_t pre_build_count;
    const char** post_build_scripts;// Post-build scripts
    size_t post_build_count;

    // scripts object (npm-like): key-value pairs
    const char** script_names;      // Script names ("test", "bench", etc.)
    const char** script_commands;   // Script commands
    size_t script_count;

    int max_parallel_jobs;          // Max parallel compilation jobs
    bool incremental;               // Enable incremental builds
    bool verbose;                   // Verbose output
};

// ============================================================================
// Source File Tracking
// ============================================================================

/**
 * @brief Source file state
 */
enum VJFileState {
    FILE_STATE_UNKNOWN,
    FILE_STATE_UNCHANGED,    // File hasn't changed
    FILE_STATE_MODIFIED,     // File was modified
    FILE_STATE_NEW,          // New file
    FILE_STATE_DELETED,      // File was deleted
    FILE_STATE_ERROR         // Error reading file
};

/**
 * @brief Source file info
 */
struct VJSourceFile {
    const char* path;               // Full path
    const char* relative_path;      // Relative to source dir
    uint64_t content_hash;          // Content hash for change detection
    time_t mtime;                   // Modification time
    VJFileState state;              // Current state
    const char** dependencies;      // Files this depends on
    size_t dependency_count;
    const char** dependents;        // Files that depend on this
    size_t dependent_count;
    const char* object_path;        // Compiled object path
    bool needs_recompile;           // Needs recompilation
};

// ============================================================================
// Build Cache
// ============================================================================

/**
 * @brief Cache entry
 */
struct VJCacheEntry {
    const char* source_path;        // Source file path
    uint64_t source_hash;           // Source content hash
    const char* object_path;        // Compiled object path
    time_t compile_time;            // When it was compiled
    const char** dependencies;      // Dependencies at compile time
    size_t dependency_count;
    uint64_t* dependency_hashes;    // Hash of each dependency
    bool valid;                     // Is cache entry valid
};

/**
 * @brief Build cache
 */
struct VJBuildCache {
    const char* cache_dir;          // Cache directory
    const char* cache_file;         // Cache index file
    HashTable* entries;             // source_path -> CacheEntry
    bool dirty;                     // Cache needs saving
};

// ============================================================================
// Build Task & Graph
// ============================================================================

/**
 * @brief Task status
 */
enum VJTaskStatus {
    TASK_PENDING,
    TASK_READY,              // Dependencies satisfied
    TASK_RUNNING,
    TASK_COMPLETED,
    TASK_FAILED,
    TASK_SKIPPED
};

/**
 * @brief Task type
 */
enum VJTaskType {
    TASK_COMPILE,            // Compile a source file
    TASK_LINK,               // Link objects
    TASK_SCRIPT,             // Run a script
    TASK_HOOK,               // Run a hook
    TASK_COPY,               // Copy files
    TASK_CUSTOM              // Custom task
};

/**
 * @brief Build task
 */
struct VJBuildTask {
    size_t id;                      // Task ID
    const char* name;               // Task name
    VJTaskType type;                // Task type
    VJTaskStatus status;            // Current status
    VJSourceFile* source;           // Source file (for compile)
    const char* output;             // Output path
    VJBuildTask** dependencies;     // Task dependencies
    size_t dependency_count;
    VJBuildTask** dependents;       // Tasks depending on this
    size_t dependent_count;
    time_t start_time;              // When task started
    time_t end_time;                // When task ended
    const char* error_message;      // Error if failed
    int exit_code;                  // Exit code
};

/**
 * @brief Build graph
 */
struct VJBuildGraph {
    VJBuildTask** tasks;            // All tasks
    size_t task_count;
    size_t task_capacity;
    VJBuildTask** ready_queue;      // Tasks ready to run
    size_t ready_count;
    size_t completed_count;         // Completed task count
    size_t failed_count;            // Failed task count
    pthread_mutex_t lock;           // Thread safety
    pthread_cond_t cond;            // Condition variable
};

// ============================================================================
// Build Hooks
// ============================================================================

/**
 * @brief Hook type
 */
enum VJHookType {
    HOOK_PRE_BUILD,          // Before build starts
    HOOK_POST_BUILD,         // After build completes
    HOOK_PRE_COMPILE,        // Before each file compile
    HOOK_POST_COMPILE,       // After each file compile
    HOOK_PRE_LINK,           // Before linking
    HOOK_POST_LINK,          // After linking
    HOOK_ON_ERROR,           // On any error
    HOOK_ON_SUCCESS          // On successful build
};

/**
 * @brief Hook callback function
 */
using VJHookCallback = int(VJBuildSystem* bs, void* context);

/**
 * @brief Build hook
 */
struct VJBuildHook {
    VJHookType type;                // Hook type
    const char* name;               // Hook name
    VJHookCallback* callback;       // Callback function
    void* context;                  // User context
    int priority;                   // Execution priority (lower = earlier)
};

// ============================================================================
// Build Scripts
// ============================================================================

/**
 * @brief Script type
 */
enum VJScriptType {
    SCRIPT_SHELL,            // Shell script
    SCRIPT_VJ,               // VJ script
    SCRIPT_PYTHON,           // Python script
    SCRIPT_NODE              // Node.js script
};

/**
 * @brief Build script
 */
struct VJBuildScript {
    const char* name;               // Script name
    const char* path;               // Script path
    VJScriptType type;              // Script type
    const char** args;              // Arguments
    size_t arg_count;
    const char* working_dir;        // Working directory
    int timeout_seconds;            // Timeout (0 = no timeout)
};

// ============================================================================
// Build Result
// ============================================================================

/**
 * @brief Build result
 */
struct VJBuildResult {
    bool success;                   // Build succeeded
    int files_compiled;             // Number of files compiled
    int files_skipped;              // Number of files skipped (cached)
    int files_failed;               // Number of files that failed
    double compile_time_seconds;    // Total compile time
    double link_time_seconds;       // Linking time
    double total_time_seconds;      // Total build time
    const char* output_path;        // Path to output
    size_t output_size;             // Output file size
    const char** warnings;          // Warning messages
    size_t warning_count;
    const char** errors;            // Error messages
    size_t error_count;
};

// ============================================================================
// Build System
// ============================================================================

/**
 * @brief Build system state
 */
struct VJBuildSystem {
    Arena* arena;                   // Memory arena
    VJBuildConfig* config;          // Build configuration
    VJBuildCache* cache;            // Build cache
    VJBuildGraph* graph;            // Build graph
    VJBuildTarget* current_target;  // Current build target
    HashTable* source_files;        // Source file map
    VJBuildHook** hooks;            // Registered hooks
    size_t hook_count;
    int worker_count;               // Number of worker threads
    pthread_t* workers;             // Worker threads
    bool building;                  // Currently building
    bool cancelled;                 // Build cancelled
    char error_message[1024];       // Last error message
    VJBuildResult* last_result;     // Last build result
};

// ============================================================================
// Build Configuration API
// ============================================================================

/**
 * @brief Create default compiler options
 */
VJCompilerOptions compiler_options_default(void);

/**
 * @brief Create debug compiler options
 */
VJCompilerOptions compiler_options_debug(void);

/**
 * @brief Create release compiler options
 */
VJCompilerOptions compiler_options_release(void);

/**
 * @brief Create default linker options
 */
VJLinkerOptions vj_linker_options_default(void);

/**
 * @brief Create a build target
 */
VJBuildTarget* build_target_create(Arena* arena, const char* name, VJBuildTargetType type);

/**
 * @brief Free a build target
 */
void build_target_free(VJBuildTarget* target);

/**
 * @brief Load build configuration from file
 */
VJBuildConfig* build_config_load(Arena* arena, const char* path);

/**
 * @brief Create default build configuration
 */
VJBuildConfig* build_config_default(Arena* arena, const char* project_name);

/**
 * @brief Save build configuration to file
 */
bool build_config_save(const VJBuildConfig* config, const char* path);

/**
 * @brief Free build configuration
 */
void build_config_free(VJBuildConfig* config);

/**
 * @brief Get a target by name
 */
VJBuildTarget* build_config_get_target(VJBuildConfig* config, const char* name);

// ============================================================================
// Build Cache API
// ============================================================================

/**
 * @brief Create build cache
 */
VJBuildCache* build_cache_create(Arena* arena, const char* cache_dir);

/**
 * @brief Load build cache from disk
 */
bool build_cache_load(VJBuildCache* cache);

/**
 * @brief Save build cache to disk
 */
bool build_cache_save(VJBuildCache* cache);

/**
 * @brief Check if file needs recompilation
 */
bool build_cache_needs_rebuild(VJBuildCache* cache, const char* source_path,
                               uint64_t source_hash, const char** deps,
                               size_t dep_count, const uint64_t* dep_hashes);

/**
 * @brief Update cache entry after compilation
 */
void build_cache_update(VJBuildCache* cache, const char* source_path,
                        uint64_t source_hash, const char* object_path,
                        const char** deps, size_t dep_count, const uint64_t* dep_hashes);

/**
 * @brief Invalidate cache entry
 */
void build_cache_invalidate(VJBuildCache* cache, const char* source_path);

/**
 * @brief Clear entire cache
 */
void build_cache_clear(VJBuildCache* cache);

/**
 * @brief Free build cache
 */
void build_cache_free(VJBuildCache* cache);

// ============================================================================
// Build Graph API
// ============================================================================

/**
 * @brief Create build graph
 */
VJBuildGraph* build_graph_create(Arena* arena);

/**
 * @brief Add task to graph
 */
VJBuildTask* build_graph_add_task(VJBuildGraph* graph, const char* name, VJTaskType type);

/**
 * @brief Add dependency between tasks
 */
void build_graph_add_dependency(VJBuildTask* task, VJBuildTask* dependency);

/**
 * @brief Topological sort of tasks
 */
bool build_graph_sort(VJBuildGraph* graph);

/**
 * @brief Get next ready task
 */
VJBuildTask* build_graph_next_ready(VJBuildGraph* graph);

/**
 * @brief Mark task completed
 */
void build_graph_task_complete(VJBuildGraph* graph, VJBuildTask* task, bool success);

/**
 * @brief Free build graph
 */
void build_graph_free(VJBuildGraph* graph);

// ============================================================================
// Build System API
// ============================================================================

/**
 * @brief Create build system
 */
VJBuildSystem* build_system_create(Arena* arena, VJBuildConfig* config);

/**
 * @brief Free build system
 */
void build_system_free(VJBuildSystem* bs);

/**
 * @brief Discover source files
 */
int build_system_discover_sources(VJBuildSystem* bs);

/**
 * @brief Analyze dependencies
 */
bool build_system_analyze_dependencies(VJBuildSystem* bs);

/**
 * @brief Build the project
 */
VJBuildResult* build_system_build(VJBuildSystem* bs, const char* target_name);

/**
 * @brief Rebuild (ignore cache)
 */
VJBuildResult* build_system_rebuild(VJBuildSystem* bs, const char* target_name);

/**
 * @brief Clean build artifacts
 */
bool build_system_clean(VJBuildSystem* bs, const char* target_name);

/**
 * @brief Cancel ongoing build
 */
void build_system_cancel(VJBuildSystem* bs);

/**
 * @brief Get last error message
 */
const char* build_system_get_error(VJBuildSystem* bs);

/**
 * @brief Get last build result
 */
VJBuildResult* build_system_get_result(VJBuildSystem* bs);

// ============================================================================
// Parallel Compilation API
// ============================================================================

/**
 * @brief Set number of parallel jobs
 */
void build_system_set_jobs(VJBuildSystem* bs, int jobs);

/**
 * @brief Get optimal job count for system
 */
int build_system_optimal_jobs(void);

// ============================================================================
// Build Hooks API
// ============================================================================

/**
 * @brief Register a build hook
 */
void build_system_add_hook(VJBuildSystem* bs, VJHookType type, 
                           const char* name, VJHookCallback* callback,
                           void* context, int priority);

/**
 * @brief Remove a hook by name
 */
void build_system_remove_hook(VJBuildSystem* bs, const char* name);

/**
 * @brief Run hooks of a given type
 */
int build_system_run_hooks(VJBuildSystem* bs, VJHookType type);

// ============================================================================
// Build Scripts API
// ============================================================================

/**
 * @brief Create a build script
 */
VJBuildScript* build_script_create(Arena* arena, const char* name, 
                                   const char* path, VJScriptType type);

/**
 * @brief Run a build script
 */
int build_script_run(VJBuildScript* script);

/**
 * @brief Run script with timeout
 */
int build_script_run_timeout(VJBuildScript* script, int timeout_seconds);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Hash file contents
 */
uint64_t build_hash_file(const char* path);

/**
 * @brief Hash string
 */
uint64_t build_hash_string(const char* str, size_t len);

/**
 * @brief Get file modification time
 */
time_t build_get_mtime(const char* path);

/**
 * @brief Check if file exists
 */
bool build_file_exists(const char* path);

/**
 * @brief Create directory recursively
 */
bool build_mkdir_p(const char* path);

/**
 * @brief Find files matching pattern
 */
int build_glob(const char* pattern, const char*** out_files, Arena* arena);

/**
 * @brief Get CPU count
 */
int build_get_cpu_count(void);

#endif // VJ_BUILD_H
