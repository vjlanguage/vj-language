#include <doctest/doctest.h>
#include <memory>
#include <filesystem>
#include <system_error>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <sys/stat.h>
#include "support/isolated_module_runner.hpp"
#include "process_utils.h"
#include "vj/object_file.hpp"

// Test C code to compile
static const char* test_c_code =
    "#include <stdio.h>\n"
    "\n"
    "int global_var = 42;\n"
    "static int static_var = 100;\n"
    "\n"
    "extern int external_func(int x);\n"
    "\n"
    "int add(int a, int b) {\n"
    "    return a + b;\n"
    "}\n"
    "\n"
    "static int multiply(int a, int b) {\n"
    "    return a * b;\n"
    "}\n"
    "\n"
    "int main() {\n"
    "    printf(\"Result: %d\\n\", add(3, 4));\n"
    "    external_func(global_var);\n"
    "    return 0;\n"
    "}\n";

// Write test file
static bool write_test_file(const char* path, const char* content) {
    FILE* f = fopen(path, "w");
    if (!f) {
        perror("Failed to create test file");
        return false;
    }

    size_t const len = strlen(content);
    if (fwrite(content, 1, len, f) != len) {
        perror("Failed to write test file");
        fclose(f);
        return false;
    }
    
    fclose(f);
    return true;
}

// Compile C file to object file
static bool compile_to_object(const char* src_path, const char* obj_path) {
#ifdef __APPLE__
    char* const compiler_args[] = {const_cast<char*>("clang"), const_cast<char*>("-c"),
                                   const_cast<char*>(src_path), const_cast<char*>("-o"),
                                   const_cast<char*>(obj_path), nullptr};
    return vj_test_run_process("clang", compiler_args);
#elif _WIN32
    char* const compiler_args[] = {const_cast<char*>("cl"), const_cast<char*>("/c"),
                                   const_cast<char*>(src_path), nullptr};
    return vj_test_run_process("cl", compiler_args);
#else
    char* const compiler_args[] = {const_cast<char*>("gcc"), const_cast<char*>("-c"),
                                   const_cast<char*>(src_path), const_cast<char*>("-o"),
                                   const_cast<char*>(obj_path), nullptr};
    return vj_test_run_process("gcc", compiler_args);
#endif
}

// Check if file exists
static bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

// Verify expected symbols are present
static bool symbol_name_matches(const char* actual, const char* c_name) {
#ifdef __APPLE__
    return actual && c_name && actual[0] == '_' && strcmp(actual + 1, c_name) == 0;
#else
    return actual && c_name && strcmp(actual, c_name) == 0;
#endif
}

static bool verify_symbols(const ObjectFileInfo* info) {
    if (!info || info->num_symbols == 0) {
        printf("ERROR: No symbols found\n");
        return false;
    }
    
    bool found_main = false;
    bool found_add = false;
    
    for (size_t i = 0; i < info->num_symbols; i++) {
        ObjectSymbol const* sym = &info->symbols[i];

        if (symbol_name_matches(sym->name, "main")) {
            found_main = true;
            printf("✓ Found 'main' function (bind=%s, defined=%d)\n",
                   symbol_binding_name(sym->binding), static_cast<int>(sym->is_defined));
        }
        else if (symbol_name_matches(sym->name, "add")) {
            found_add = true;
            printf("✓ Found 'add' function (bind=%s, defined=%d)\n",
                   symbol_binding_name(sym->binding), static_cast<int>(sym->is_defined));
        }
        else if (symbol_name_matches(sym->name, "global_var")) {
            printf("✓ Found 'global_var' (bind=%s, defined=%d)\n",
                   symbol_binding_name(sym->binding), static_cast<int>(sym->is_defined));
        }
        else if (symbol_name_matches(sym->name, "external_func")) {
            printf("✓ Found 'external_func' (bind=%s, defined=%d)\n",
                   symbol_binding_name(sym->binding), static_cast<int>(sym->is_defined));

            // This should be undefined
            if (sym->is_defined) {
                printf("ERROR: external_func should be undefined!\n");
                return false;
            }
        }
    }
    
    if (!found_main) {
        printf("ERROR: 'main' symbol not found\n");
        return false;
    }
    
    if (!found_add) {
        printf("ERROR: 'add' symbol not found\n");
        return false;
    }
    
    printf("\nSymbol verification: PASSED\n");
    return true;
}

// Verify sections
static bool verify_sections(const ObjectFileInfo* info) {
    if (!info || info->num_sections == 0) {
        printf("ERROR: No sections found\n");
        return false;
    }
    
    bool found_text = false;
    bool found_data = false;
    
    for (size_t i = 0; i < info->num_sections; i++) {
        ObjectSection const* sect = &info->sections[i];

        // Look for code section (.text, __text, or .code)
        if (strstr(sect->name, "text") != nullptr || 
            strstr(sect->name, "TEXT") != nullptr ||
            strstr(sect->name, "code") != nullptr ||
            strstr(sect->name, "CODE") != nullptr) {
            found_text = true;
            printf("✓ Found code section: %s (size=%llu, exec=%d)\n", sect->name,
                   (unsigned long long)sect->size, static_cast<int>(sect->is_executable));
        }
        
        // Look for data section (.data, __data, or .DATA)
        if (strstr(sect->name, "data") != nullptr ||
            strstr(sect->name, "DATA") != nullptr) {
            found_data = true;
            printf("✓ Found data section: %s (size=%llu, write=%d)\n", sect->name,
                   (unsigned long long)sect->size, static_cast<int>(sect->is_writable));
        }
    }
    
    if (!found_text) {
        printf("WARNING: No code section found\n");
    }
    
    if (!found_data) {
        printf("WARNING: No data section found\n");
    }
    
    printf("\nSection verification: %s\n", found_text ? "PASSED" : "WARNING");
    return true;
}

// Test undefined symbol extraction
static void test_undefined_extraction(const ObjectFileInfo* info) {
    printf("\n=== Testing Undefined Symbol Extraction ===\n");
    
    size_t count = 0;
    ObjectSymbol const** undef = object_file_get_undefined_symbols(info, &count);
    
    printf("Found %zu undefined symbols:\n", count);
    for (size_t i = 0; i < count; i++) {
        printf("  - %s\n", undef[i]->name);
    }
    
    free(const_cast<void*>(reinterpret_cast<const void*>(undef)));
}

TEST_CASE("object_file_integration") {
    const auto source_path = vj::test::module_temp_root() / "vj_test_object.c";
    const auto object_path = vj::test::module_temp_root() / "vj_test_object.o";
    struct TempFiles {
        std::filesystem::path source;
        std::filesystem::path object;
        ~TempFiles() {
            std::error_code error;
            std::filesystem::remove(source, error);
            std::filesystem::remove(object, error);
        }
    } cleanup{source_path, object_path};

    printf("1. Creating test C file...\n");
    REQUIRE(write_test_file(source_path.c_str(), test_c_code));

    printf("\n2. Compiling to object file...\n");
    REQUIRE(compile_to_object(source_path.c_str(), object_path.c_str()));
    REQUIRE(file_exists(object_path.c_str()));

    printf("\n3. Detecting object file format...\n");
    const ObjectFormat format = object_file_detect_format(object_path.c_str());
    printf("   Format: %s\n", object_format_name(format));
    REQUIRE(format != OBJ_FORMAT_UNKNOWN);

    printf("\n4. Parsing object file...\n");
    std::unique_ptr<ObjectFileInfo, decltype(&object_file_free)> info(
        object_file_read(object_path.c_str()), &object_file_free);
    REQUIRE(info != nullptr);

    printf("   Successfully parsed!\n");
    printf("   Format: %s\n", object_format_name(info->format));
    printf("   Architecture: %s\n", object_arch_name(info->arch));
    printf("   Relocatable: %s\n", info->is_relocatable ? "yes" : "no");
    printf("   Sections: %zu\n", info->num_sections);
    printf("   Symbols: %zu\n", info->num_symbols);

    printf("\n5. Verifying sections...\n");
    REQUIRE(verify_sections(info.get()));

    printf("\n6. Verifying symbols...\n");
    REQUIRE(verify_symbols(info.get()));

    test_undefined_extraction(info.get());

    printf("\n7. Testing symbol lookup...\n");
    ObjectSymbol const* main_sym = object_file_find_symbol(
        info.get(),
#ifdef __APPLE__
        "_main"
#else
        "main"
#endif
    );
    if (main_sym) printf("   Found 'main' via lookup\n");
    else printf("   ERROR: Failed to find 'main'\n");

    printf("\n8. Dumping object file info...\n");
    object_file_dump(info.get());
}
