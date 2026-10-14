/**
 * @file native.h
 * @brief Native Code Generation for VJ Language
 * 
 * This module provides ahead-of-time native code generation capabilities.
 * 
 * Architecture: Supports x86_64 and ARM64 targets.
 */

#ifndef VJ_NATIVE_HPP
#define VJ_NATIVE_HPP

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "vj/ir.hpp"
#include "vj/bytecode.hpp"

// ============================================================================
// Target Architecture
// ============================================================================

/**
 * @brief Native target architecture
 */
enum VjNativeTarget {
    VJ_TARGET_UNKNOWN = 0,
    VJ_TARGET_X86_64,
    VJ_TARGET_ARM64,
    VJ_TARGET_X86,
    VJ_TARGET_ARM,
    VJ_TARGET_WASM,
    VJ_TARGET_COUNT
};

/**
 * @brief Target operating system
 */
enum VjNativeOS {
    VJ_NATIVE_OS_UNKNOWN = 0,
    VJ_NATIVE_OS_LINUX,
    VJ_NATIVE_OS_MACOS,
    VJ_NATIVE_OS_WINDOWS,
    VJ_NATIVE_OS_FREEBSD,
    VJ_NATIVE_OS_WASM,
    VJ_NATIVE_OS_COUNT
};

/**
 * @brief Target triple (arch-os-abi)
 */
struct VjTargetTriple {
    VjNativeTarget arch;
    VjNativeOS os;
    const char* abi;        // e.g., "gnu", "musl", "msvc"
    const char* cpu;        // specific CPU model (optional)
    const char* features;   // CPU features (optional)
};

// ============================================================================
// Native Code Configuration
// ============================================================================

/**
 * @brief Optimization level for native code generation
 */
enum VjNativeOptLevel {
    VJ_OPT_NONE = 0,    // No optimization (fast compile)
    VJ_OPT_BASIC,       // Basic optimizations
    VJ_OPT_DEFAULT,     // Default optimization level
    VJ_OPT_AGGRESSIVE,  // Aggressive optimization (slower compile)
    VJ_OPT_SIZE,        // Optimize for size
};

/**
 * @brief Debug information level
 */
enum VjDebugInfoLevel {
    VJ_DEBUG_NONE = 0,
    VJ_DEBUG_LINE,      // Line numbers only
    VJ_DEBUG_FULL,      // Full debug info
};

/**
 * @brief Native code generation configuration
 */
struct VjNativeConfig {
    VjTargetTriple target;
    VjNativeOptLevel opt_level;
    VjDebugInfoLevel debug_level;
    
    // Code generation options
    bool pic;               // Position-independent code
    bool pie;               // Position-independent executable
    bool stack_protector;   // Stack smashing protection
    bool frame_pointer;     // Keep frame pointer
    
    // Output options
    bool emit_assembly;     // Generate assembly listing
    bool emit_object;       // Generate object file
    bool emit_executable;   // Generate executable
    
    // Size limits
    size_t max_code_size;       // Maximum code section size
    size_t max_data_size;       // Maximum data section size
    size_t stack_alignment;     // Stack alignment requirement
};

// ============================================================================
// Native Code Sections
// ============================================================================

/**
 * @brief Section types in generated native code
 */
enum VjSectionType {
    VJ_SECTION_TEXT = 0,    // Executable code
    VJ_SECTION_DATA,        // Initialized data
    VJ_SECTION_BSS,         // Uninitialized data
    VJ_SECTION_RODATA,      // Read-only data
    VJ_SECTION_SYMTAB,      // Symbol table
    VJ_SECTION_STRTAB,      // String table
    VJ_SECTION_RELA,        // Relocations with addend
    VJ_SECTION_UNDEF,       // Undefined section (external symbols)
    VJ_SECTION_COUNT
};

/**
 * @brief A section of native code/data
 */
struct VjNativeSection {
    VjSectionType type;
    const char* name;
    uint8_t* data;
    size_t size;
    size_t capacity;
    size_t alignment;
    uint32_t flags;
};

// ============================================================================
// Symbols and Relocations
// ============================================================================

/**
 * @brief Symbol binding
 */
enum VjSymbolBinding {
    VJ_BIND_LOCAL = 0,
    VJ_BIND_GLOBAL,
    VJ_BIND_WEAK,
};

/**
 * @brief Symbol type
 */
enum VjSymbolType {
    VJ_SYM_NOTYPE = 0,
    VJ_SYM_FUNC,
    VJ_SYM_DATA,
    VJ_SYM_SECTION,
    VJ_SYM_FILE,
};

/**
 * @brief Native symbol entry
 */
struct VjNativeSymbol {
    const char* name;
    VjSymbolBinding binding;
    VjSymbolType type;
    VjSectionType section;
    uint64_t offset;
    uint64_t size;
};

/**
 * @brief Relocation type
 */
enum VjRelocType {
    VJ_RELOC_NONE = 0,
    VJ_RELOC_ABS64,         // Absolute 64-bit
    VJ_RELOC_ABS32,         // Absolute 32-bit
    VJ_RELOC_REL32,         // PC-relative 32-bit
    VJ_RELOC_PLT32,         // PLT entry
    VJ_RELOC_GOT64,         // GOT entry
    VJ_RELOC_BRANCH,        // Branch target
    VJ_RELOC_CALL,          // Function call
};

/**
 * @brief Relocation entry
 */
struct VjRelocation {
    VjRelocType type;
    VjSectionType section;
    uint64_t offset;
    int64_t addend;
    uint32_t symbol_index;
};

// ============================================================================
// Native Code Generator
// ============================================================================

/**
 * @brief Native code generator state
 */
struct VjNativeStats {
    size_t functions_compiled;
    size_t bytes_generated;
    size_t relocations_applied;
    uint64_t compile_time_ns;
};

struct VjNativeCodeGen {
    VjNativeConfig config;
    
    // Sections
    VjNativeSection sections[VJ_SECTION_COUNT];
    
    // Symbol table
    VjNativeSymbol* symbols;
    size_t symbol_count;
    size_t symbol_capacity;
    
    // Relocations
    VjRelocation* relocations;
    size_t reloc_count;
    size_t reloc_capacity;
    
    // String table for symbol names
    char* string_table;
    size_t string_table_size;
    size_t string_table_capacity;
    
    // Error state
    char error_message[256];
    bool has_error;
    
    // Statistics
    VjNativeStats stats;
};

// ============================================================================
// API Functions
// ============================================================================

// Configuration
VjNativeConfig vj_native_default_config(void);
VjTargetTriple vj_native_host_target(void);
const char* vj_native_target_name(VjNativeTarget target);
const char* vj_native_os_name(VjNativeOS os);

// Code generator lifecycle
VjNativeCodeGen* vj_native_create(const VjNativeConfig* config);
void vj_native_destroy(VjNativeCodeGen* gen);
void vj_native_reset(VjNativeCodeGen* gen);

// Code generation from IR
bool vj_native_compile_ir(VjNativeCodeGen* gen, IRFunction* func);
bool vj_native_compile_module(VjNativeCodeGen* gen, IRModule* module);

// Code generation from bytecode
bool vj_native_compile_bytecode(VjNativeCodeGen* gen, BCModule* chunk);

// Symbol management
uint32_t vj_native_add_symbol(VjNativeCodeGen* gen, const VjNativeSymbol* symbol);
VjNativeSymbol* vj_native_find_symbol(VjNativeCodeGen* gen, const char* name);
bool vj_native_export_symbol(VjNativeCodeGen* gen, const char* name);

// Relocation management
bool vj_native_add_relocation(VjNativeCodeGen* gen, const VjRelocation* reloc);
bool vj_native_apply_relocations(VjNativeCodeGen* gen, uint64_t base_address);

// Section access
VjNativeSection* vj_native_get_section(VjNativeCodeGen* gen, VjSectionType type);
size_t vj_native_section_size(VjNativeCodeGen* gen, VjSectionType type);

// Output generation
bool vj_native_emit_object(VjNativeCodeGen* gen, const char* filename);
bool vj_native_emit_assembly(VjNativeCodeGen* gen, const char* filename);
uint8_t* vj_native_get_code(VjNativeCodeGen* gen, size_t* size);

// Error handling
bool vj_native_has_error(VjNativeCodeGen* gen);
const char* vj_native_get_error(VjNativeCodeGen* gen);
void vj_native_clear_error(VjNativeCodeGen* gen);

// Statistics
void vj_native_print_stats(VjNativeCodeGen* gen);

#endif // VJ_NATIVE_H
