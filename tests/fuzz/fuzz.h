/**
 * VJ Language Fuzzing Test Infrastructure
 * 
 * Provides harnesses for fuzz testing critical components like the lexer,
 * parser, and serialization formats.
 */

#ifndef VJ_FUZZ_H
#define VJ_FUZZ_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// Fuzz Target Types
// ============================================================================

typedef enum {
    FUZZ_TARGET_LEXER,
    FUZZ_TARGET_PARSER,
    FUZZ_TARGET_JSON,
    FUZZ_TARGET_XML,
    FUZZ_TARGET_WASM,
    FUZZ_TARGET_IR,
    FUZZ_TARGET_MODULE_LOADER,
    FUZZ_TARGET_COUNT
} FuzzTarget;

typedef enum {
    FUZZ_RESULT_OK = 0,
    FUZZ_RESULT_CRASH,
    FUZZ_RESULT_TIMEOUT,
    FUZZ_RESULT_OOM,
    FUZZ_RESULT_ASSERTION,
    FUZZ_RESULT_SANITIZER,
    FUZZ_RESULT_SKIP
} FuzzResult;

// ============================================================================
// Fuzz Configuration
// ============================================================================

typedef struct {
    FuzzTarget target;
    size_t max_input_size;
    size_t max_iterations;
    uint32_t timeout_ms;
    bool use_asan;
    bool use_msan;
    bool use_ubsan;
    const char* corpus_dir;
    const char* crash_dir;
    const char* artifact_prefix;
    bool print_coverage;
    uint32_t seed;
} FuzzConfig;

FuzzConfig fuzz_config_default(FuzzTarget target);

// ============================================================================
// Fuzz Statistics
// ============================================================================

typedef struct {
    size_t total_runs;
    size_t crashes_found;
    size_t timeouts;
    size_t oom_errors;
    size_t unique_crashes;
    size_t corpus_size;
    double coverage_pct;
    double exec_per_sec;
    uint64_t total_time_ms;
} FuzzStats;

// ============================================================================
// Fuzz Harness API
// ============================================================================

/**
 * Initialize fuzzing subsystem
 */
bool fuzz_init(const FuzzConfig* config);

/**
 * Run a single fuzz iteration with the given input
 */
FuzzResult fuzz_run_one(const uint8_t* data, size_t size);

/**
 * Run continuous fuzzing for the configured number of iterations
 */
FuzzStats fuzz_run(void);

/**
 * Shutdown fuzzing subsystem
 */
void fuzz_shutdown(void);

// ============================================================================
// Corpus Management
// ============================================================================

/**
 * Add input to the corpus
 */
bool fuzz_corpus_add(const uint8_t* data, size_t size);

/**
 * Load corpus from directory
 */
bool fuzz_corpus_load(const char* dir);

/**
 * Minimize corpus
 */
bool fuzz_corpus_minimize(void);

/**
 * Get corpus size
 */
size_t fuzz_corpus_size(void);

// ============================================================================
// Crash Handling
// ============================================================================

/**
 * Save crash-inducing input
 */
bool fuzz_save_crash(const uint8_t* data, size_t size, const char* reason);

/**
 * Reproduce a saved crash
 */
FuzzResult fuzz_reproduce(const char* crash_file);

/**
 * Minimize crash-inducing input
 */
bool fuzz_minimize_crash(const char* crash_file, const char* output_file);

// ============================================================================
// Target-Specific Harnesses
// ============================================================================

FuzzResult fuzz_lexer(const uint8_t* data, size_t size);
FuzzResult fuzz_parser(const uint8_t* data, size_t size);
FuzzResult fuzz_json(const uint8_t* data, size_t size);
FuzzResult fuzz_xml(const uint8_t* data, size_t size);
FuzzResult fuzz_wasm(const uint8_t* data, size_t size);
FuzzResult fuzz_ir(const uint8_t* data, size_t size);
FuzzResult fuzz_module_loader(const uint8_t* data, size_t size);

// ============================================================================
// Mutation Strategies
// ============================================================================

typedef enum {
    MUTATE_BIT_FLIP,
    MUTATE_BYTE_FLIP,
    MUTATE_ARITHMETIC,
    MUTATE_INTERESTING,
    MUTATE_BLOCK_DELETE,
    MUTATE_BLOCK_INSERT,
    MUTATE_BLOCK_OVERWRITE,
    MUTATE_DICTIONARY,
    MUTATE_SPLICE,
    MUTATE_HAVOC
} MutateStrategy;

/**
 * Apply mutation to input
 */
size_t fuzz_mutate(uint8_t* data, size_t size, size_t max_size, MutateStrategy strategy);

/**
 * Generate random input
 */
size_t fuzz_generate(uint8_t* data, size_t max_size, FuzzTarget target);

// ============================================================================
// Dictionary Support
// ============================================================================

/**
 * Load dictionary for target
 */
bool fuzz_dict_load(const char* dict_file);

/**
 * Add token to dictionary
 */
bool fuzz_dict_add(const uint8_t* token, size_t len);

// ============================================================================
// LibFuzzer Entry Point (for integration with libFuzzer/AFL)
// ============================================================================

#ifdef FUZZ_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);
int LLVMFuzzerInitialize(int* argc, char*** argv);
#endif

#endif // VJ_FUZZ_H
