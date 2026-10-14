/**
 * @file linker.h
 * @brief Bytecode Linker - Combine multiple .vjbc files into one
 * @author VJ Language Team
 * @version 1.0.0
 * @date 2026-02-06
 * 
 * The bytecode linker combines multiple compiled VJ bytecode modules
 * into a single executable or library module. It handles:
 * 
 * - Symbol resolution across modules
 * - Constant pool merging and deduplication
 * - Function table consolidation
 * - External symbol binding
 * - Entry point selection
 * - Relocation of addresses
 * 
 * Usage:
 *   Linker* linker = linker_create(arena);
 *   linker_add_module(linker, module1);
 *   linker_add_module(linker, module2);
 *   BCModule* linked = linker_link(linker);
 */

#ifndef VJ_LINKER_HPP
#define VJ_LINKER_HPP

#include "vj/arena.hpp"
#include "bytecode.hpp"
#include "vj/hashtable.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct Linker;
struct LinkerSymbol;
struct LinkerModule;

// ============================================================================
// Linker Configuration
// ============================================================================

/**
 * @brief Linker options
 */
struct LinkerOptions {
    const char* entry_point;    // Entry point function (default: "main")
    bool require_entry_point;   // Executables require one; dependency images do not
    bool eliminate_dead_code;   // Remove unreachable code
    bool strip_debug_info;      // Remove debug information
    bool verbose;               // Verbose output
};

// ============================================================================
// Symbol Types
// ============================================================================

/**
 * @brief Symbol type
 */
enum SymbolType {
    SYM_FUNCTION,       // Function symbol
    SYM_GLOBAL,         // Global variable
    SYM_CONSTANT,       // Constant value
    SYM_EXTERNAL,       // External reference (unresolved)
};

/**
 * @brief Symbol visibility
 */
enum SymbolVisibility {
    SYM_PRIVATE,        // Private to module
    SYM_PUBLIC,         // Exported from module
    SYM_EXTERNAL_REF,   // External reference
};

/**
 * @brief Linker symbol
 */
struct LinkerSymbol {
    const char* name;           // Symbol name
    SymbolType type;            // Symbol type
    SymbolVisibility visibility;// Visibility
    size_t module_id;           // Source module ID
    size_t offset;              // Offset in source module
    size_t linked_offset;       // Offset in linked output
    bool resolved;              // Symbol resolved
};

/**
 * @brief Module info during linking
 */
struct LinkerModule {
    BCModule* bc_module;        // Original bytecode module
    size_t module_id;           // Module ID in linker
    const char* name;           // Module name
    size_t code_offset;         // Code section offset in output
    size_t const_offset;        // Constant pool offset in output
    size_t func_offset;         // Function table offset in output
};

/**
 * @brief Linker state
 */
struct Linker {
    Arena* arena;               // Memory arena
    LinkerOptions options;      // Linker options
    
    // Input modules
    LinkerModule** modules;     // Array of modules to link
    size_t module_count;
    size_t module_capacity;
    
    // Symbol table
    HashTable* symbols;         // name -> LinkerSymbol
    LinkerSymbol** symbol_list; // All symbols (ordered)
    size_t symbol_count;
    
    // Constant pool (merged)
    BCConstant** constants;     // Deduplicated constants
    size_t* const_source_module; // Which module each constant came from
    size_t** const_remap;       // Per-module const index remapping
    size_t constant_count;
    HashTable* const_map;       // constant -> index (for dedup)
    
    // Function table (merged)
    BCFuncDef** functions;      // All functions
    size_t function_count;
    
    // Code section (merged)
    uint8_t* code;              // Combined bytecode
    size_t code_size;
    size_t code_capacity;
    
    // Error tracking
    const char** errors;        // Error messages
    size_t error_count;
};

// ============================================================================
// Linker API
// ============================================================================

/**
 * @brief Create a new linker
 */
Linker* linker_create(Arena* arena);

/**
 * @brief Set linker options
 */
void linker_set_options(Linker* linker, LinkerOptions options);

/**
 * @brief Add a bytecode module to be linked
 * Returns module ID, or -1 on error
 */
int linker_add_module(Linker* linker, BCModule* module, const char* name);

/**
 * @brief Add a bytecode module from file
 * Returns module ID, or -1 on error
 */
int linker_add_module_file(Linker* linker, const char* filename);

/**
 * @brief Link all added modules into a single module
 * Returns NULL on error
 */
BCModule* linker_link(Linker* linker);

/**
 * @brief Get linker errors
 */
const char** linker_get_errors(Linker* linker, size_t* count_out);

/**
 * @brief Check if linker has errors
 */
bool linker_has_errors(Linker* linker);

/**
 * @brief Free linker resources
 */
void linker_free(Linker* linker);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Create default linker options
 */
LinkerOptions linker_options_default(void);

/**
 * @brief Link multiple bytecode files (convenience function)
 * 
 * @param filenames Array of .vjbc file paths
 * @param file_count Number of files
 * @param output_file Output .vjbc file path
 * @param options Linker options
 * @return true on success, false on error
 */
bool linker_link_files(const char** filenames, size_t file_count,
                       const char* output_file, LinkerOptions options);

#endif // VJ_LINKER_H
