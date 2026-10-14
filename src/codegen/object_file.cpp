/**
 * @file object_file.cpp
 * @brief Object File Parsing Implementation - Common Utilities
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/object_file.hpp"

#include "vj/object_file_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#define object_file_detect_format object_file_detect_format_impl
#define object_file_read object_file_read_impl
#define object_file_free object_file_free_impl
#define object_file_dump object_file_dump_impl
#define object_file_find_symbol object_file_find_symbol_impl
#define object_file_get_undefined_symbols object_file_get_undefined_symbols_impl
#define object_file_get_defined_symbols object_file_get_defined_symbols_impl
#define object_file_is_compatible object_file_is_compatible_impl
#define object_file_read_wasm object_file_read_wasm_impl
#define object_format_name object_format_name_impl
#define object_arch_name object_arch_name_impl
#define symbol_type_name symbol_type_name_impl
#define symbol_binding_name symbol_binding_name_impl

namespace vj::codegen {


// ============================================================================
// Format Detection
// ============================================================================

ObjectFormat object_file_detect_format(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return OBJ_FORMAT_UNKNOWN;
    
    // Read magic bytes
    unsigned char magic[16];
    size_t const read = fread(magic, 1, 16, f);
    fclose(f);
    
    if (read < 4) return OBJ_FORMAT_UNKNOWN;
    
    // ELF: 0x7F 'E' 'L' 'F'
    if (magic[0] == 0x7F && magic[1] == 'E' && magic[2] == 'L' && magic[3] == 'F') {
        return OBJ_FORMAT_ELF;
    }
    
    // Mach-O: 0xFEEDFACE (32-bit), 0xFEEDFACF (64-bit), 0xCAFEBABE (fat binary)
    uint32_t const m = (magic[0] << 24) | (magic[1] << 16) | (magic[2] << 8) | magic[3];
    if (m == 0xFEEDFACE || m == 0xFEEDFACF || m == 0xCAFEBABE ||
        m == 0xCEFAEDFE || m == 0xCFFAEDFE) { // Little-endian variants
        return OBJ_FORMAT_MACHO;
    }
    
    // PE/COFF: 'MZ' signature
    if (magic[0] == 'M' && magic[1] == 'Z') {
        return OBJ_FORMAT_PE;
    }
    
    // COFF object: Check for machine type at start
    uint16_t const machine = magic[0] | (magic[1] << 8);
    if (machine == 0x014c || machine == 0x8664) { // IMAGE_FILE_MACHINE_I386, AMD64
        return OBJ_FORMAT_COFF;
    }
    
    // WebAssembly: '\0asm'
    if (magic[0] == 0 && magic[1] == 'a' && magic[2] == 's' && magic[3] == 'm') {
        return OBJ_FORMAT_WASM;
    }
    
    return OBJ_FORMAT_UNKNOWN;
}

// ============================================================================
// Main API
// ============================================================================

ObjectFileInfo* object_file_read(const char* path) {
    if (!path) return nullptr;

    ObjectFormat const format = object_file_detect_format(path);

    switch (format) {
        case OBJ_FORMAT_ELF:
            return object_file_read_elf(path);
        case OBJ_FORMAT_MACHO:
            return object_file_read_macho(path);
        case OBJ_FORMAT_COFF:
        case OBJ_FORMAT_PE:
            return object_file_read_coff(path);
        case OBJ_FORMAT_WASM:
            return object_file_read_wasm(path);
        default:
            fprintf(stderr, "Unsupported object file format: %s\n", path);
            return nullptr;
    }
}

void object_file_free(ObjectFileInfo* info) {
    if (!info) return;
    
    // Free sections
    if (info->sections) {
        for (size_t i = 0; i < info->num_sections; i++) {
            vj_heap_free((void*)info->sections[i].name);
        }
        vj_heap_free(info->sections);
    }
    
    // Free symbols
    if (info->symbols) {
        for (size_t i = 0; i < info->num_symbols; i++) {
            vj_heap_free((void*)info->symbols[i].name);
        }
        vj_heap_free(info->symbols);
    }
    
    // Free relocations
    vj_heap_free(info->relocations);
    
    // Free dependencies
    if (info->dependencies) {
        for (size_t i = 0; i < info->dependency_count; i++) {
            vj_heap_free(info->dependencies[i]);
        }
        vj_heap_free(info->dependencies);
    }
    
    // Free filename
    vj_heap_free((void*)info->filename);
    
    // Free internal data
    vj_heap_free(info->internal_data);
    
    vj_heap_free(info);
}

// ============================================================================
// Symbol Lookup
// ============================================================================

const ObjectSymbol* object_file_find_symbol(const ObjectFileInfo* info, const char* name) {
    if (!info || !name) return nullptr;
    
    for (size_t i = 0; i < info->num_symbols; i++) {
        if (info->symbols[i].name && strcmp(info->symbols[i].name, name) == 0) {
            return &info->symbols[i];
        }
    }
    
    return nullptr;
}

const ObjectSymbol** object_file_get_undefined_symbols(const ObjectFileInfo* info, size_t* count_out) {
    if (!info || !count_out) return nullptr;
    
    // Count undefined symbols
    size_t count = 0;
    for (size_t i = 0; i < info->num_symbols; i++) {
        if (!info->symbols[i].is_defined && info->symbols[i].section_index == 0) {
            count++;
        }
    }
    
    if (count == 0) {
        *count_out = 0;
        return nullptr;
    }
    
    // Allocate array
    const ObjectSymbol** result = (const ObjectSymbol**)vj_heap_alloc(count * sizeof(ObjectSymbol*));
    size_t idx = 0;
    
    for (size_t i = 0; i < info->num_symbols; i++) {
        if (!info->symbols[i].is_defined && info->symbols[i].section_index == 0) {
            result[idx++] = &info->symbols[i];
        }
    }
    
    *count_out = count;
    return result;
}

const ObjectSymbol** object_file_get_defined_symbols(const ObjectFileInfo* info, size_t* count_out) {
    if (!info || !count_out) return nullptr;
    
    // Count defined global symbols
    size_t count = 0;
    for (size_t i = 0; i < info->num_symbols; i++) {
        if (info->symbols[i].is_defined && info->symbols[i].binding == OBJ_SYM_BIND_GLOBAL) {
            count++;
        }
    }
    
    if (count == 0) {
        *count_out = 0;
        return nullptr;
    }
    
    // Allocate array
    const ObjectSymbol** result = (const ObjectSymbol**)vj_heap_alloc(count * sizeof(ObjectSymbol*));
    size_t idx = 0;
    
    for (size_t i = 0; i < info->num_symbols; i++) {
        if (info->symbols[i].is_defined && info->symbols[i].binding == OBJ_SYM_BIND_GLOBAL) {
            result[idx++] = &info->symbols[i];
        }
    }
    
    *count_out = count;
    return result;
}

bool object_file_is_compatible(const ObjectFileInfo* info, ObjectArchitecture target_arch) {
    if (!info) return false;
    return info->arch == target_arch;
}

// ============================================================================
// Debug Dumping
// ============================================================================

void object_file_dump(const ObjectFileInfo* info) {
    if (!info) return;
    
    printf("Object File: %s\n", info->filename);
    printf("  Format: %s\n", object_format_name(info->format));
    printf("  Architecture: %s (%d-bit)\n", object_arch_name(info->arch), info->bits);
    printf("  Byte Order: %s\n", info->is_big_endian ? "Big Endian" : "Little Endian");
    printf("  Type: %s%s\n",
           info->is_relocatable ? "Executable" : "Object",
           info->is_shared ? " (Shared Library)" : "");
    
    if (info->is_relocatable) {
        printf("  Entry Point: 0x%llx\n", (unsigned long long)info->entry_point);
    }
    
    // Sections
    printf("\nSections (%zu):\n", info->num_sections);
    for (size_t i = 0; i < info->num_sections && i < 20; i++) {
        const ObjectSection* sec = &info->sections[i];
        printf("  [%2zu] %-20s size=%-8llu addr=0x%08llx\n",
               i, sec->name ? sec->name : "(null)",
               (unsigned long long)sec->size,
               (unsigned long long)sec->address);
    }
    if (info->num_sections > 20) {
        printf("  ... and %zu more sections\n", info->num_sections - 20);
    }
    
    // Symbols
    printf("\nSymbols (%zu):\n", info->num_symbols);
    size_t shown = 0;
    for (size_t i = 0; i < info->num_symbols && shown < 30; i++) {
        const ObjectSymbol* sym = &info->symbols[i];
        if (!sym->name || strlen(sym->name) == 0) continue;
        
        printf("  %-30s %s %-8s size=%-6llu sec=%-4u val=0x%llx\n",
               sym->name,
               sym->is_defined ? "D" : "U",
               symbol_binding_name(sym->binding),
               (unsigned long long)sym->size,
               sym->section_index,
               (unsigned long long)sym->value);
        shown++;
    }
    if (info->num_symbols > 30) {
        printf("  ... and %zu more symbols\n", info->num_symbols - 30);
    }
    
    // Dependencies
    if (info->dependency_count > 0) {
        printf("\nDependencies (%zu):\n", info->dependency_count);
        for (size_t i = 0; i < info->dependency_count; i++) {
            printf("  %s\n", info->dependencies[i]);
        }
    }
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* object_format_name(ObjectFormat format) {
    switch (format) {
        case OBJ_FORMAT_ELF: return "ELF";
        case OBJ_FORMAT_MACHO: return "Mach-O";
        case OBJ_FORMAT_COFF: return "COFF";
        case OBJ_FORMAT_PE: return "PE";
        case OBJ_FORMAT_WASM: return "WASM";
        default: return "Unknown";
    }
}

const char* object_arch_name(ObjectArchitecture arch) {
    switch (arch) {
        case OBJ_ARCH_X86: return "x86";
        case OBJ_ARCH_X86_64: return "x86_64";
        case OBJ_ARCH_ARM: return "ARM";
        case OBJ_ARCH_ARM64: return "ARM64";
        case OBJ_ARCH_WASM32: return "WASM32";
        case OBJ_ARCH_WASM64: return "WASM64";
        default: return "Unknown";
    }
}

const char* symbol_type_name(ObjSymbolType type) {
    switch (type) {
        case OBJ_SYM_TYPE_UNKNOWN: return "UNKNOWN";
        case OBJ_SYM_TYPE_DATA: return "DATA";
        case OBJ_SYM_TYPE_FUNCTION: return "FUNCTION";
        case OBJ_SYM_TYPE_SECTION: return "SECTION";
        case OBJ_SYM_TYPE_FILE: return "FILE";
        case OBJ_SYM_TYPE_COMMON: return "COMMON";
        case OBJ_SYM_TYPE_TLS: return "TLS";
        default: return "UNKNOWN";
    }
}

const char* symbol_binding_name(ObjSymbolBinding binding) {
    switch (binding) {
        case OBJ_SYM_BIND_LOCAL: return "LOCAL";
        case OBJ_SYM_BIND_GLOBAL: return "GLOBAL";
        case OBJ_SYM_BIND_WEAK: return "WEAK";
        default: return "UNKNOWN";
    }
}

// ============================================================================
// Stubs for Format-Specific Parsers (implemented in separate files)
// ============================================================================

// These are declared weak so they can be optionally provided
__attribute__((weak))
ObjectFileInfo* object_file_read_elf(const char* path) {
    (void)path;
    fprintf(stderr, "ELF support not compiled in\n");
    return nullptr;
}

__attribute__((weak))
ObjectFileInfo* object_file_read_macho(const char* path) {
    (void)path;
    fprintf(stderr, "Mach-O support not compiled in\n");
    return nullptr;
}

__attribute__((weak))
ObjectFileInfo* object_file_read_coff(const char* path) {
    (void)path;
    fprintf(stderr, "COFF support not compiled in\n");
    return nullptr;
}

__attribute__((weak))
ObjectFileInfo* object_file_read_wasm(const char* path) {
    (void)path;
    fprintf(stderr, "WASM support not compiled in\n");
    return nullptr;
}

}  // namespace vj::codegen
