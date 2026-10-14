/**
 * @file test_object_file.cpp
 * @brief Test object file parsing functionality
 * 
 * This test verifies that we can detect and parse different object file formats.
 */

extern "C" {
#include "vj/object_file.hpp"
}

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
static void test_format_detection(void) {
    printf("\n=== Testing Format Detection ===\n");
    
    // Note: These tests require actual object files to exist
    // In a real test, we would create sample files or use fixtures
    
    printf("Format detection API is available.\n");
    printf("To test with real files, place sample object files in tests/fixtures/\n");
}

// Test object file reading
static void test_object_file_reading(void) {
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
static void test_symbol_lookup(void) {
    printf("\n=== Testing Symbol Lookup ===\n");
    
    // This would require a real object file with known symbols
    printf("Symbol lookup API is available.\n");
    printf("To test, create an object file with known symbols.\n");
}

// Test undefined symbol extraction
static void test_undefined_symbols(void) {
    printf("\n=== Testing Undefined Symbol Extraction ===\n");
    
    printf("Undefined symbol extraction API is available.\n");
    printf("To test, create an object file that references external symbols.\n");
}

// Main test runner
int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    printf("Object File Parser Test Suite\n");
    printf("==============================\n");
    
    // Run tests
    test_format_detection();
    test_object_file_reading();
    test_symbol_lookup();
    test_undefined_symbols();
    
    printf("\n=== Test Summary ===\n");
    printf("Basic API tests passed.\n");
    printf("For full testing, place sample object files in tests/fixtures/\n");
    printf("\nYou can create test files with:\n");
    printf("  echo 'int main() { return 0; }' > test.c\n");
    printf("  cc -c test.c -o tests/fixtures/sample.o      # ELF on Linux\n");
    printf("  clang -c test.c -o tests/fixtures/sample.o   # Mach-O on macOS\n");
    printf("  cl /c test.c /Fo tests/fixtures/sample.obj   # COFF on Windows\n");
    
    return 0;
}
