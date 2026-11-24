#include <doctest/doctest.h>
#include "vj/native_codegen.hpp"
#include "vj/linker_diagnostics.hpp"
#include "process_utils.h"
#include "support/isolated_module_runner.hpp"
#include <filesystem>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

TEST_CASE("native_linker_create_destroy") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    REQUIRE((linker) != nullptr);
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_add_object") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // add_object returns void, just call it
    native_linker_add_object(linker, "test.o");
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_add_shared_lib") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_shared_lib(linker, "c");
    native_linker_add_shared_lib(linker, "m");
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_set_output") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_output(linker, "test.out");
    
    // Verify output was set
    const char* output = native_linker_get_output_path(linker);
    REQUIRE((output) != nullptr);
    REQUIRE(std::strcmp((output), ("test.out")) == 0);
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_set_entry_point") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_entry(linker, "_start");
    
    const char* entry = native_linker_get_entry_point(linker);
    REQUIRE(std::strcmp((entry), ("_start")) == 0);
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_shared_library") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_shared(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_shared(linker)));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_pie_mode") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_pie(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_pie(linker)));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_static_linking") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_static(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_static(linker)));
    
    native_linker_destroy(linker);
}

// ============================================================================
// Phase 5 Features Tests
// ============================================================================

TEST_CASE("native_linker_lto_modes") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Test off
    native_linker_set_lto(linker, LTO_MODE_OFF);
    REQUIRE((native_linker_get_lto_mode(linker)) == (LTO_MODE_OFF));
    
    // Test full
    native_linker_set_lto(linker, LTO_MODE_FULL);
    REQUIRE((native_linker_get_lto_mode(linker)) == (LTO_MODE_FULL));
    
    // Test thin
    native_linker_set_lto(linker, LTO_MODE_THIN);
    REQUIRE((native_linker_get_lto_mode(linker)) == (LTO_MODE_THIN));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_incremental_linking") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_incremental(linker, true);
    native_linker_set_cache_dir(linker, ".cache");
    
    REQUIRE(static_cast<bool>(native_linker_is_incremental(linker)));
    REQUIRE(std::strcmp((native_linker_get_cache_dir(linker)), (".cache")) == 0);
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_linker_script") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_linker_script(linker, "custom.ld");
    
    REQUIRE(std::strcmp((native_linker_get_linker_script(linker)), ("custom.ld")) == 0);
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_gc_sections") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_gc_sections(linker, true);
    native_linker_set_print_gc_stats(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_gc_sections(linker)));
    REQUIRE(static_cast<bool>(native_linker_is_print_gc_stats(linker)));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_debug_info") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    native_linker_set_split_debug(linker, true);
    native_linker_set_dwarf_version(linker, 4);
    
    REQUIRE((native_linker_get_debug_info(linker)) == (DEBUG_INFO_FULL));
    REQUIRE(static_cast<bool>(native_linker_is_split_debug(linker)));
    REQUIRE((native_linker_get_dwarf_version(linker)) == (4));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_security_features") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_stack_protector(linker, true);
    native_linker_set_relro(linker, true);
    native_linker_set_nx(linker, true);
    native_linker_set_fortify(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_stack_protector(linker)));
    REQUIRE(static_cast<bool>(native_linker_is_relro_full(linker)));
    REQUIRE(static_cast<bool>(native_linker_is_nx_enabled(linker)));
    REQUIRE(static_cast<bool>(native_linker_is_fortify(linker)));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_library_versioning") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_soname(linker, "libtest.so.1");
    native_linker_set_compatibility_version(linker, "1.0.0");
    native_linker_set_current_version(linker, "1.2.3");
    
    REQUIRE(std::strcmp((native_linker_get_soname(linker)), ("libtest.so.1")) == 0);
    REQUIRE(std::strcmp((native_linker_get_compat_version(linker)), ("1.0.0")) == 0);
    REQUIRE(std::strcmp((native_linker_get_current_version(linker)), ("1.2.3")) == 0);
    
    native_linker_destroy(linker);
}

#ifdef __APPLE__
TEST_CASE("native_linker_frameworks") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_framework_path(linker, "/System/Library/Frameworks");
    native_linker_add_framework(linker, "Foundation");
    native_linker_add_framework(linker, "CoreFoundation");
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_universal_binary") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_architecture(linker, "x86_64");
    native_linker_add_architecture(linker, "arm64");
    native_linker_set_create_universal(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_create_universal(linker)));
    
    native_linker_destroy(linker);
}
#endif

// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE("native_linker_verbose_mode") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_verbose(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_verbose(linker)));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_strip_symbols") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_set_strip(linker, true);
    
    REQUIRE(static_cast<bool>(native_linker_is_strip(linker)));
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_rpaths") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_rpath(linker, "/usr/local/lib");
    native_linker_add_rpath(linker, "$ORIGIN/lib");
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_library_paths") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    native_linker_add_library_path(linker, "/usr/lib");
    native_linker_add_library_path(linker, "/usr/local/lib");
    
    native_linker_destroy(linker);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST_CASE("native_linker_null_checks") {
    // These should not crash
    native_linker_destroy(nullptr);
    native_linker_add_object(nullptr, "test.o");
    native_linker_set_output(nullptr, "out");
    
    // Creating with no objects should still work
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    REQUIRE((linker) != nullptr);
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_empty_strings") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Empty strings should be handled gracefully
    native_linker_set_output(linker, "");
    native_linker_set_entry(linker, "");
    native_linker_add_shared_lib(linker, "");
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_many_objects") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Add many objects to test dynamic array expansion
    for (int i = 0; i < 100; i++) {
        char name[64];
        snprintf(name, sizeof(name), "test%d.o", i);
        native_linker_add_object(linker, name);
    }
    
    native_linker_destroy(linker);
}

TEST_CASE("native_linker_many_libraries") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    for (int i = 0; i < 50; i++) {
        char name[64];
        snprintf(name, sizeof(name), "lib%d", i);
        native_linker_add_shared_lib(linker, name);
    }
    
    native_linker_destroy(linker);
}

// ============================================================================
// Compatibility Tests
// ============================================================================

TEST_CASE("native_linker_all_features_together") {
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Configure all features at once
    native_linker_set_output(linker, "test.exe");
    native_linker_set_entry(linker, "main");
    native_linker_set_verbose(linker, true);
    native_linker_set_shared(linker, false);
    native_linker_set_pie(linker, true);
    native_linker_set_static(linker, false);
    native_linker_set_strip(linker, false);
    
    native_linker_set_lto(linker, LTO_MODE_THIN);
    native_linker_set_incremental(linker, true);
    native_linker_set_cache_dir(linker, ".cache");
    native_linker_set_gc_sections(linker, true);
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    native_linker_set_dwarf_version(linker, 5);
    native_linker_set_relro(linker, true);
    native_linker_set_nx(linker, true);
    
    // All features should be set correctly
    REQUIRE(std::strcmp((native_linker_get_output_path(linker)), ("test.exe")) == 0);
    REQUIRE(static_cast<bool>(native_linker_is_pie(linker)));
    REQUIRE((native_linker_get_lto_mode(linker)) == (LTO_MODE_THIN));
    REQUIRE(static_cast<bool>(native_linker_is_gc_sections(linker)));
    REQUIRE(static_cast<bool>(native_linker_is_relro_full(linker)));
    
    native_linker_destroy(linker);
}

#ifdef __linux__
static void write_fake_zig(const char* path, int link_exit_code, bool emit_tail_error) {
    FILE* file = fopen(path, "w");
    REQUIRE((file) != nullptr);
    fprintf(file,
            "#!/bin/sh\n"
            "if [ \"$1\" = \"version\" ]; then echo 0.16.0; exit 0; fi\n"
            "i=0\n"
            "while [ $i -lt 70000 ]; do printf x; i=$((i + 1)); done\n");
    if (emit_tail_error) {
        fprintf(file, "printf '\\nerror: retained-tail-diagnostic\\n'\n");
    }
    fprintf(file, "exit %d\n", link_exit_code);
    REQUIRE((fclose(file)) == (0));
    REQUIRE((chmod(path, 0700)) == (0));
}

TEST_CASE("native_linker_drains_large_success_output") {
    const auto fake_zig = vj::test::module_temp_root() / "fake-zig-success.sh";
    const auto output = vj::test::module_temp_root() / "fake-link-success";
    write_fake_zig(fake_zig.c_str(), 0, false);
    REQUIRE((setenv("VJ_ZIG", fake_zig.c_str(), 1)) == (0));
    REQUIRE((setenv("VJ_USE_SYSTEM_LINKER", "1", 1)) == (0));

    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    native_linker_add_object(linker, "unused.o");
    native_linker_set_output(linker, output.c_str());
    char* error = nullptr;
    REQUIRE(static_cast<bool>(native_linker_link(linker, &error)));
    REQUIRE((error) == nullptr);
    native_linker_destroy(linker);

    unsetenv("VJ_USE_SYSTEM_LINKER");
    unsetenv("VJ_ZIG");
    std::filesystem::remove(fake_zig);
}

TEST_CASE("native_linker_retains_large_output_error_tail") {
    const auto fake_zig = vj::test::module_temp_root() / "fake-zig-failure.sh";
    const auto output = vj::test::module_temp_root() / "fake-link-failure";
    write_fake_zig(fake_zig.c_str(), 7, true);
    REQUIRE((setenv("VJ_ZIG", fake_zig.c_str(), 1)) == (0));
    REQUIRE((setenv("VJ_USE_SYSTEM_LINKER", "1", 1)) == (0));

    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    native_linker_add_object(linker, "unused.o");
    native_linker_set_output(linker, output.c_str());
    char* error = nullptr;
    REQUIRE_FALSE(static_cast<bool>(native_linker_link(linker, &error)));
    REQUIRE((error) != nullptr);
    REQUIRE((strstr(error, "Linker failed with exit code 7")) != nullptr);
    REQUIRE((strstr(error, "error: retained-tail-diagnostic")) != nullptr);
    native_linker_free_error(error);
    native_linker_destroy(linker);

    unsetenv("VJ_USE_SYSTEM_LINKER");
    unsetenv("VJ_ZIG");
    std::filesystem::remove(fake_zig);
}
#endif

