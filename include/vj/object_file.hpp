/**
 * @file object_file.h
 * @brief Object File Parsing and Inspection for VJ Language
 * @date 2026-03-02
 * 
 * Provides utilities for parsing and inspecting object files in various formats:
 * - ELF (Executable and Linkable Format) - Linux, BSD
 * - Mach-O (Mach Object) - macOS, iOS
 * - COFF/PE (Common Object File Format) - Windows
 * - WASM (WebAssembly)
 * 
 * These tools enable symbol resolution, validation, and diagnostics during linking.
 */

#ifndef VJ_OBJECT_FILE_HPP
#define VJ_OBJECT_FILE_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// ============================================================================
// Object File Formats
// ============================================================================

/**
 * @brief Supported object file formats
 */
enum ObjectFormat {
    OBJ_FORMAT_UNKNOWN = 0,
    OBJ_FORMAT_ELF,         // Linux, BSD (Executable and Linkable Format)
    OBJ_FORMAT_MACHO,       // macOS, iOS (Mach-O)
    OBJ_FORMAT_COFF,        // Windows object files
    OBJ_FORMAT_PE,          // Windows executables
    OBJ_FORMAT_WASM,        // WebAssembly
};

/**
 * @brief Object file architecture
 */
enum ObjectArchitecture {
    OBJ_ARCH_UNKNOWN = 0,
    OBJ_ARCH_X86,
    OBJ_ARCH_X86_64,
    OBJ_ARCH_ARM,
    OBJ_ARCH_ARM64,
    OBJ_ARCH_MIPS,
    OBJ_ARCH_RISCV,
    OBJ_ARCH_WASM32,
    OBJ_ARCH_WASM64,
};

// ============================================================================
// Symbol Information
// ============================================================================

/**
 * @brief Object file symbol type
 */
enum ObjSymbolType {
    OBJ_SYM_TYPE_UNKNOWN = 0,   // No type specified
    OBJ_SYM_TYPE_DATA,          // Data object (variable)
    OBJ_SYM_TYPE_FUNCTION,      // Function
    OBJ_SYM_TYPE_SECTION,       // Section
    OBJ_SYM_TYPE_FILE,          // Source file name
    OBJ_SYM_TYPE_COMMON,        // Common data object
    OBJ_SYM_TYPE_TLS,           // Thread-local storage
};

/**
 * @brief Object file symbol binding/visibility
 */
enum ObjSymbolBinding {
    OBJ_SYM_BIND_LOCAL = 0,     // Local symbol (static)
    OBJ_SYM_BIND_GLOBAL,        // Global symbol (exported)
    OBJ_SYM_BIND_WEAK,          // Weak symbol (can be overridden)
};

/**
 * @brief Symbol information
 */
struct ObjectSymbol {
    const char* name;           // Symbol name (NULL-terminated)
    uint64_t value;             // Symbol value/address
    uint64_t size;              // Symbol size in bytes
    ObjSymbolType type;         // Symbol type
    ObjSymbolBinding binding;   // Symbol binding
    uint16_t section_index;     // Section index (0 = undefined)
    bool is_defined;            // Is symbol defined in this file?
};

// ============================================================================
// Section Information
// ============================================================================

/**
 * @brief Section type
 */
enum SectionType {
    SEC_TYPE_NULL = 0,      // Inactive section
    SEC_TYPE_CODE,          // Executable code (.text)
    SEC_TYPE_DATA,          // Initialized data (.data, .rodata)
    SEC_TYPE_BSS,           // Uninitialized data (.bss)
    SEC_TYPE_DEBUG,         // Debug information
    SEC_TYPE_SYMTAB,        // Symbol table
    SEC_TYPE_STRTAB,        // String table
    SEC_TYPE_RELA,          // Relocation entries with addends
    SEC_TYPE_HASH,          // Symbol hash table
    SEC_TYPE_DYNAMIC,       // Dynamic linking information
    SEC_TYPE_NOTE,          // Notes
    SEC_TYPE_REL,           // Relocation entries without addends
    SEC_TYPE_DYNSYM,        // Dynamic symbol table
};

/**
 * @brief Section flags
 */
enum SectionFlags {
    SEC_FLAG_WRITE = 0x1,       // Writable
    SEC_FLAG_ALLOC = 0x2,       // Occupies memory
    SEC_FLAG_EXEC = 0x4,        // Executable
    SEC_FLAG_MERGE = 0x10,      // Can be merged
    SEC_FLAG_STRINGS = 0x20,    // Contains null-terminated strings
    SEC_FLAG_TLS = 0x400,       // Thread-local storage
};

/**
 * @brief Section information
 */
struct ObjectSection {
    const char* name;           // Section name
    uint64_t size;              // Section size in bytes
    uint64_t address;           // Virtual address in memory
    uint64_t file_offset;       // Offset in file
    SectionType type;           // Section type
    bool is_writable;           // Is section writable?
    bool is_executable;         // Is section executable?
    uint32_t link;              // Link to another section
    uint32_t info;              // Additional section information
};

// ============================================================================
// Relocation Information
// ============================================================================

/**
 * @brief Relocation type (platform-specific)
 */
enum RelocationType {
    REL_TYPE_NONE = 0,
    REL_TYPE_ABSOLUTE,      // Absolute addressing
    REL_TYPE_PC_RELATIVE,   // PC-relative addressing
    REL_TYPE_GOT,           // Global Offset Table
    REL_TYPE_PLT,           // Procedure Linkage Table
    REL_TYPE_COPY,          // Copy relocation
};

/**
 * @brief Relocation entry
 */
struct ObjectRelocation {
    uint64_t offset;            // Offset of the storage unit being relocated
    uint32_t symbol_index;      // Symbol table index
    RelocationType type;        // Relocation type
    int64_t addend;             // Constant addend (for RELA)
};

// ============================================================================
// Main Object File Structure
// ============================================================================

/**
 * @brief Complete object file information
 */
struct ObjectFileInfo {
    // Format and architecture
    ObjectFormat format;
    ObjectArchitecture arch;
    const char* filename;       // File path
    
    // Metadata
    uint8_t bits;               // 32 or 64 bit
    bool is_big_endian;         // Byte order
    bool is_relocatable;        // Is this an object file (vs executable)?
    bool is_shared;             // Is this a shared library?
    
    // Sections
    ObjectSection* sections;
    size_t num_sections;
    
    // Symbols
    ObjectSymbol* symbols;
    size_t num_symbols;
    
    // Relocations
    ObjectRelocation* relocations;
    size_t relocation_count;
    
    // Dependencies (shared libraries needed)
    char** dependencies;
    size_t dependency_count;
    
    // Entry point (for executables)
    uint64_t entry_point;
    
    // Internal data (format-specific)
    void* internal_data;
    
};

// ============================================================================
// Object File Inspection API
// ============================================================================

/**
 * @brief Detect object file format from file magic numbers
 * @param path File path
 * @return Detected format, or OBJ_FORMAT_UNKNOWN if not recognized
 */
ObjectFormat object_file_detect_format(const char* path);

/**
 * @brief Read and parse object file
 * @param path File path
 * @return Parsed object file info, or NULL on error
 *         Caller must free with object_file_free()
 */
ObjectFileInfo* object_file_read(const char* path);

/**
 * @brief Free object file info
 * @param info Object file info to free
 */
void object_file_free(ObjectFileInfo* info);

/**
 * @brief Dump object file information to stdout (for debugging)
 * @param info Object file info
 */
void object_file_dump(const ObjectFileInfo* info);

/**
 * @brief Find symbol by name
 * @param info Object file info
 * @param name Symbol name to find
 * @return Symbol info, or NULL if not found
 */
const ObjectSymbol* object_file_find_symbol(const ObjectFileInfo* info, const char* name);

/**
 * @brief Get all undefined symbols (needed from other files)
 * @param info Object file info
 * @param count_out Output parameter for count
 * @return Array of undefined symbols
 */
const ObjectSymbol** object_file_get_undefined_symbols(const ObjectFileInfo* info, size_t* count_out);

/**
 * @brief Get all defined global symbols (exported)
 * @param info Object file info
 * @param count_out Output parameter for count
 * @return Array of defined global symbols
 */
const ObjectSymbol** object_file_get_defined_symbols(const ObjectFileInfo* info, size_t* count_out);

/**
 * @brief Check if object file is compatible with target architecture
 * @param info Object file info
 * @param target_arch Target architecture
 * @return true if compatible
 */
bool object_file_is_compatible(const ObjectFileInfo* info, ObjectArchitecture target_arch);

// ============================================================================
// Format-Specific Parsers
// ============================================================================

/**
 * @brief Parse ELF (Linux) object file
 * @param path File path
 * @return Parsed object file info, or NULL on error
 */
ObjectFileInfo* object_file_read_elf(const char* path);

/**
 * @brief Parse Mach-O (macOS) object file
 * @param path File path
 * @return Parsed object file info, or NULL on error
 */
ObjectFileInfo* object_file_read_macho(const char* path);

/**
 * @brief Parse COFF/PE (Windows) object file
 * @param path File path
 * @return Parsed object file info, or NULL on error
 */
ObjectFileInfo* object_file_read_coff(const char* path);

/**
 * @brief Parse WebAssembly object file
 * @param path File path
 * @return Parsed object file info, or NULL on error
 */
ObjectFileInfo* object_file_read_wasm(const char* path);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get human-readable format name
 * @param format Object format
 * @return Format name string
 */
const char* object_format_name(ObjectFormat format);

/**
 * @brief Get human-readable architecture name
 * @param arch Object architecture
 * @return Architecture name string
 */
const char* object_arch_name(ObjectArchitecture arch);

/**
 * @brief Get human-readable symbol type name
 * @param type Symbol type
 * @return Symbol type name string
 */
const char* symbol_type_name(ObjSymbolType type);

/**
 * @brief Get human-readable symbol binding name
 * @param binding Symbol binding
 * @return Symbol binding name string
 */
const char* symbol_binding_name(ObjSymbolBinding binding);

#endif // VJ_OBJECT_FILE_H
