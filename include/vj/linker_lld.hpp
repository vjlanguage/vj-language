/**
 * @file linker_lld.h
 * @brief LLD Linker Integration
 * 
 * Integration with LLVM's LLD linker for fast, cross-platform linking.
 * LLD is invoked as a subprocess with carefully constructed arguments.
 */

#ifndef VJ_LINKER_LLD_HPP
#define VJ_LINKER_LLD_HPP

#include <stdbool.h>
#include <stddef.h>

// Forward declaration
struct NativeLinker;

/**
 * LLD Linker Type - Different LLD variants for different object formats
 */
enum LLDType {
    LLD_TYPE_ELF,       // ld.lld - For ELF (Linux, BSD)
    LLD_TYPE_MACHO,     // ld64.lld - For Mach-O (macOS, iOS)
    LLD_TYPE_COFF,      // lld-link - For PE/COFF (Windows)
    LLD_TYPE_WASM,      // wasm-ld - For WebAssembly
};

/**
 * LLD Configuration
 */
struct LLDConfig {
    const char* lld_path;       // Path to LLD executable (auto-detected if NULL)
    LLDType type;               // Which LLD variant to use
    bool enable_lto;            // Enable Link-Time Optimization
    bool enable_thinlto;        // Enable ThinLTO (faster than full LTO)
    bool gc_sections;           // Remove unused sections
    bool print_gc_sections;     // Print removed sections
    bool build_id;              // Add build ID section
    bool print_map;             // Generate link map
    const char* map_file;       // Link map output file
    int thread_count;           // Number of threads (0 = auto)
};

/**
 * LLD Error Information
 */
struct LLDError {
    char* message;              // Error message
    char* symbol;               // Symbol name (if applicable)
    char* file;                 // File name (if applicable)
    int line;                   // Line number (if applicable)
};

/**
 * Initialize LLD configuration with defaults
 * 
 * @param config Configuration structure to initialize
 * @param type LLD type to use (ELF, Mach-O, COFF, WASM)
 */
void lld_config_init(LLDConfig* config, LLDType type);

/**
 * Auto-detect which LLD type to use based on target platform
 * 
 * @param target_triple Target triple (e.g., "x86_64-linux-gnu")
 * @return Appropriate LLD type
 */
LLDType lld_detect_type(const char* target_triple);

/**
 * Find LLD executable path
 * 
 * @param type LLD type to find
 * @return Path to LLD executable, or NULL if not found (caller must free)
 */
char* lld_find_executable(LLDType type);

/**
 * Link using LLD
 * 
 * @param linker Native linker context
 * @param config LLD configuration
 * @param error Output parameter for error message (caller must free)
 * @return true on success, false on failure
 */
bool lld_link(NativeLinker* linker, const LLDConfig* config, char** error);

/**
 * Parse LLD error output to extract structured error information
 * 
 * @param stderr_output LLD stderr output
 * @param errors Array to store parsed errors (allocated by function)
 * @param error_count Number of errors parsed
 * @return true if parsing succeeded
 */
bool lld_parse_errors(const char* stderr_output, LLDError** errors, size_t* error_count);

/**
 * Free LLD error array
 * 
 * @param errors Error array
 * @param count Number of errors
 */
void lld_free_errors(LLDError* errors, size_t count);

/**
 * Get human-readable name for LLD type
 * 
 * @param type LLD type
 * @return Type name
 */
const char* lld_type_name(LLDType type);

/**
 * Check if LLD is available on the system
 * 
 * @param type LLD type to check
 * @return true if available
 */
bool lld_is_available(LLDType type);

#endif // VJ_LINKER_LLD_H
