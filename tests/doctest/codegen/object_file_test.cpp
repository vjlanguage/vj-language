#include <doctest/doctest.h>
#include "vj/object_file.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>

// Helper function to print object file info
static void print_object_info(const ObjectFileInfo* info) {
    if (!info) {
        printf("  Failed to parse file\n");
        return;
    }
    
    printf("  Format: %s\n", object_format_name(info->format));
    printf("  Architecture: %s\n", object_arch_name(info->arch));
    printf("  Relocatable: %s\n", info->is_relocatable ? "yes" : "no");
    printf("  Sections: %zu\n", info->num_sections);
    
    // Print first few sections
    for (size_t i = 0; i < info->num_sections && i < 5; i++) {
        ObjectSection const* sect = &info->sections[i];
        printf("    [%zu] %s: size=%llu, addr=0x%llx, %s%s\n",
               i, sect->name, 
               (unsigned long long)sect->size,
               (unsigned long long)sect->address,
               sect->is_writable ? "W" : "-",
               sect->is_executable ? "X" : "-");
    }
    
    if (info->num_sections > 5) {
        printf("    ... and %zu more sections\n", info->num_sections - 5);
    }
    
    printf("  Symbols: %zu\n", info->num_symbols);
    
    // Print first few symbols
    for (size_t i = 0; i < info->num_symbols && i < 10; i++) {
        ObjectSymbol const* sym = &info->symbols[i];
        printf("    [%zu] %s: type=%s, bind=%s, %s\n",
               i, sym->name,
               symbol_type_name(sym->type),
               symbol_binding_name(sym->binding),
               sym->is_defined ? "defined" : "undefined");
    }
    
    if (info->num_symbols > 10) {
        printf("    ... and %zu more symbols\n", info->num_symbols - 10);
    }
}

// Test format detection
TEST_CASE("format_detection") {
    printf("\n=== Testing Format Detection ===\n");
    
    // Note: These tests require actual object files to exist
    // In a real test, we would create sample files or use fixtures
    
    printf("Format detection API is available.\n");
    printf("To test with real files, place sample object files in tests/fixtures/\n");
}

// Test object file reading
TEST_CASE("object_file_reading") {
    printf("\n=== Testing Object File Reading ===\n");
    
    // Try to read a simple C object file if it exists
    const char* const test_files[] = {"tests/fixtures/sample.o",        // ELF
                                            "tests/fixtures/sample.obj",      // COFF
                                            "tests/fixtures/sample_macho.o",  // Mach-O
                                            nullptr};

    for (int i = 0; test_files[i] != nullptr; i++) {
        printf("\nTrying to read: %s\n", test_files[i]);
        
        // Detect format first
        ObjectFormat const format = object_file_detect_format(test_files[i]);
        printf("  Detected format: %s\n", object_format_name(format));
        
        if (format == OBJ_FORMAT_UNKNOWN) {
            printf("  File not found or unknown format (skipping)\n");
            continue;
        }
        
        // Try to read it
        ObjectFileInfo* info = object_file_read(test_files[i]);
        print_object_info(info);
        object_file_free(info);
    }
}

// Test symbol lookup
TEST_CASE("symbol_lookup") {
    printf("\n=== Testing Symbol Lookup ===\n");
    
    // This would require a real object file with known symbols
    printf("Symbol lookup API is available.\n");
    printf("To test, create an object file with known symbols.\n");
}

// Test undefined symbol extraction
TEST_CASE("undefined_symbols") {
    printf("\n=== Testing Undefined Symbol Extraction ===\n");
    
    printf("Undefined symbol extraction API is available.\n");
    printf("To test, create an object file that references external symbols.\n");
}

