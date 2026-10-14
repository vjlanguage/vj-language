/**
 * @file bench_native_linker.cpp
 * @brief Performance benchmarks for native linker
 */

extern "C" {
#include "vj/native_codegen.hpp"
#include "vj/linker_diagnostics.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/time.h>


// ============================================================================
// Timing Utilities
// ============================================================================

typedef struct {
    struct timeval start;
    struct timeval end;
} Timer;

static void timer_start(Timer* timer) {
    gettimeofday(&timer->start, nullptr);
}

static double timer_stop(Timer* timer) {
    gettimeofday(&timer->end, nullptr);
    double elapsed = (timer->end.tv_sec - timer->start.tv_sec) * 1000.0;
    elapsed += (timer->end.tv_usec - timer->start.tv_usec) / 1000.0;
    return elapsed;
}

#define BENCH(name, iterations, code) do { \
    Timer timer; \
    printf("Benchmarking %s (%d iterations)...\n", name, iterations); \
    timer_start(&timer); \
    for (int _i = 0; _i < iterations; _i++) { \
        code \
    } \
    double elapsed = timer_stop(&timer); \
    printf("  Total: %.2f ms\n", elapsed); \
    printf("  Per iteration: %.4f ms\n", elapsed / iterations); \
    printf("  Ops/sec: %.0f\n\n", iterations / (elapsed / 1000.0)); \
} while(0)

// ============================================================================
// Basic Operation Benchmarks
// ============================================================================

static void bench_creation_destruction(void) {
    printf("=== Linker Creation/Destruction ===\n\n");
    
    BENCH("Create and destroy", 10000, {
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        native_linker_destroy(linker);
    });
}

static void bench_configuration(void) {
    printf("=== Configuration Performance ===\n\n");
    
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    BENCH("Set output path", 100000, {
        native_linker_set_output(linker, "output.o");
    });
    
    BENCH("Set boolean flags", 100000, {
        native_linker_set_verbose(linker, true);
        native_linker_set_pie(linker, true);
        native_linker_set_strip(linker, true);
    });
    
    BENCH("Set LTO mode", 100000, {
        native_linker_set_lto(linker, LTO_MODE_FULL);
    });
    
    BENCH("Set debug info", 100000, {
        native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    });
    
    native_linker_destroy(linker);
}

static void bench_add_operations(void) {
    printf("=== Add Operations Performance ===\n\n");
    
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    BENCH("Add object files", 50000, {
        native_linker_add_object(linker, "test.o");
    });
    
    BENCH("Add libraries", 50000, {
        native_linker_add_shared_lib(linker, "c");
    });
    
    BENCH("Add library paths", 50000, {
        native_linker_add_library_path(linker, "/usr/lib");
    });
    
    BENCH("Add rpaths", 50000, {
        native_linker_add_rpath(linker, "/usr/local/lib");
    });
    
    native_linker_destroy(linker);
}

// ============================================================================
// Scaling Benchmarks
// ============================================================================

static void bench_scaling_objects(void) {
    printf("=== Scaling: Number of Objects ===\n\n");
    
    int object_counts[] = {10, 50, 100, 500, 1000, 5000};
    
    for (size_t i = 0; i < sizeof(object_counts) / sizeof(int); i++) {
        int count = object_counts[i];
        
        Timer timer;
        printf("Adding %d objects...\n", count);
        timer_start(&timer);
        
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        for (int j = 0; j < count; j++) {
            char path[256];
            snprintf(path, sizeof(path), "obj%d.o", j);
            native_linker_add_object(linker, path);
        }
        native_linker_destroy(linker);
        
        double elapsed = timer_stop(&timer);
        printf("  Time: %.2f ms (%.4f ms per object)\n\n", 
               elapsed, elapsed / count);
    }
}

static void bench_scaling_libraries(void) {
    printf("=== Scaling: Number of Libraries ===\n\n");
    
    int library_counts[] = {10, 50, 100, 500, 1000};
    
    for (size_t i = 0; i < sizeof(library_counts) / sizeof(int); i++) {
        int count = library_counts[i];
        
        Timer timer;
        printf("Adding %d libraries...\n", count);
        timer_start(&timer);
        
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        for (int j = 0; j < count; j++) {
            char name[256];
            snprintf(name, sizeof(name), "lib%d", j);
            native_linker_add_shared_lib(linker, name);
        }
        native_linker_destroy(linker);
        
        double elapsed = timer_stop(&timer);
        printf("  Time: %.2f ms (%.4f ms per library)\n\n", 
               elapsed, elapsed / count);
    }
}

static void bench_scaling_paths(void) {
    printf("=== Scaling: Number of Search Paths ===\n\n");
    
    int path_counts[] = {10, 50, 100, 500};
    
    for (size_t i = 0; i < sizeof(path_counts) / sizeof(int); i++) {
        int count = path_counts[i];
        
        Timer timer;
        printf("Adding %d library paths...\n", count);
        timer_start(&timer);
        
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        for (int j = 0; j < count; j++) {
            char path[256];
            snprintf(path, sizeof(path), "/usr/lib%d", j);
            native_linker_add_library_path(linker, path);
        }
        native_linker_destroy(linker);
        
        double elapsed = timer_stop(&timer);
        printf("  Time: %.2f ms (%.4f ms per path)\n\n", 
               elapsed, elapsed / count);
    }
}

// ============================================================================
// Feature Impact Benchmarks
// ============================================================================

static void bench_lto_impact(void) {
    printf("=== LTO Configuration Impact ===\n\n");
    
    const char* lto_modes[] = {"OFF", "FULL", "THIN"};
    LTOMode modes[] = {LTO_MODE_OFF, LTO_MODE_FULL, LTO_MODE_THIN};
    
    for (int i = 0; i < 3; i++) {
        Timer timer;
        printf("LTO Mode: %s\n", lto_modes[i]);
        timer_start(&timer);
        
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        native_linker_set_lto(linker, modes[i]);
        
        // Add 100 objects
        for (int j = 0; j < 100; j++) {
            char path[256];
            snprintf(path, sizeof(path), "obj%d.o", j);
            native_linker_add_object(linker, path);
        }
        
        native_linker_destroy(linker);
        
        double elapsed = timer_stop(&timer);
        printf("  Time: %.2f ms\n\n", elapsed);
    }
}

static void bench_debug_info_impact(void) {
    printf("=== Debug Info Level Impact ===\n\n");
    
    const char* debug_levels[] = {"NONE", "LINE", "FULL"};
    DebugInfoLevel levels[] = {DEBUG_INFO_NONE, DEBUG_INFO_LINE, DEBUG_INFO_FULL};
    
    for (int i = 0; i < 3; i++) {
        Timer timer;
        printf("Debug Level: %s\n", debug_levels[i]);
        timer_start(&timer);
        
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        native_linker_set_debug_info(linker, levels[i]);
        
        // Add 100 objects
        for (int j = 0; j < 100; j++) {
            char path[256];
            snprintf(path, sizeof(path), "obj%d.o", j);
            native_linker_add_object(linker, path);
        }
        
        native_linker_destroy(linker);
        
        double elapsed = timer_stop(&timer);
        printf("  Time: %.2f ms\n\n", elapsed);
    }
}

static void bench_security_features_impact(void) {
    printf("=== Security Features Impact ===\n\n");
    
    Timer timer;
    
    // Baseline: no security features
    printf("Baseline (no security)...\n");
    timer_start(&timer);
    {
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        for (int i = 0; i < 100; i++) {
            char path[256];
            snprintf(path, sizeof(path), "obj%d.o", i);
            native_linker_add_object(linker, path);
        }
        native_linker_destroy(linker);
    }
    double baseline = timer_stop(&timer);
    printf("  Time: %.2f ms\n\n", baseline);
    
    // With all security features
    printf("With all security features...\n");
    timer_start(&timer);
    {
        NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
        native_linker_set_stack_protector(linker, true);
        native_linker_set_relro(linker, true);
        native_linker_set_nx(linker, true);
        native_linker_set_fortify(linker, true);
        native_linker_set_pie(linker, true);
        
        for (int i = 0; i < 100; i++) {
            char path[256];
            snprintf(path, sizeof(path), "obj%d.o", i);
            native_linker_add_object(linker, path);
        }
        native_linker_destroy(linker);
    }
    double with_security = timer_stop(&timer);
    printf("  Time: %.2f ms\n", with_security);
    printf("  Overhead: %.2f ms (%.1f%%)\n\n", 
           with_security - baseline, 
           ((with_security - baseline) / baseline) * 100.0);
}

// ============================================================================
// Diagnostics Benchmarks
// ============================================================================

static void bench_diagnostics_creation(void) {
    printf("=== Diagnostics Creation Performance ===\n\n");
    
    BENCH("Create LinkerError", 50000, {
        LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "test");
        linker_error_free(error);
    });
    
    BENCH("Create SymbolResolutionReport", 10000, {
        SymbolResolutionReport* report = symbol_report_create();
        symbol_report_free(report);
    });
    
    BENCH("Create LinkMap", 10000, {
        LinkMap* map = link_map_create("output.o");
        link_map_free(map);
    });
    
    BENCH("Create LinkerStatistics", 10000, {
        LinkerStatistics* stats = linker_stats_create();
        linker_stats_free(stats);
    });
}

static void bench_diagnostics_operations(void) {
    printf("=== Diagnostics Operations Performance ===\n\n");
    
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "test");
    BENCH("Add error context", 100000, {
        linker_error_add_context(error, "symbol", "file.o", 42);
    });
    BENCH("Add error suggestion", 100000, {
        linker_error_add_suggestion(error, "Try checking the spelling");
    });
    linker_error_free(error);
    
    SymbolResolutionReport* report = symbol_report_create();
    BENCH("Add symbol to report", 50000, {
        symbol_report_add(report, "symbol", SYMBOL_SOURCE_OBJECT, "file.o");
    });
    symbol_report_free(report);
    
    LinkMap* map = link_map_create("output.o");
    BENCH("Add section to link map", 50000, {
        link_map_add_section(map, ".text", 0x1000, 0x100, "file.o");
    });
    BENCH("Add symbol to link map", 50000, {
        link_map_add_symbol(map, "symbol", 0x1000, 0x10, ".text", "file.o");
    });
    link_map_free(map);
}

// ============================================================================
// Comprehensive Benchmark
// ============================================================================

static void bench_real_world_scenario(void) {
    printf("=== Real-World Scenario ===\n\n");
    printf("Simulating: 500 object files, 20 libraries, full features\n\n");
    
    Timer timer;
    timer_start(&timer);
    
    NativeLinker* linker = native_linker_create(NATIVE_PLATFORM_HOST);
    
    // Configuration
    native_linker_set_output(linker, "program");
    native_linker_set_lto(linker, LTO_MODE_THIN);
    native_linker_set_debug_info(linker, DEBUG_INFO_FULL);
    native_linker_set_pie(linker, true);
    native_linker_set_stack_protector(linker, true);
    native_linker_set_relro(linker, true);
    native_linker_set_gc_sections(linker, true);
    
    // Add objects
    for (int i = 0; i < 500; i++) {
        char path[256];
        snprintf(path, sizeof(path), "src/module%d/file%d.o", i / 20, i % 20);
        native_linker_add_object(linker, path);
    }
    
    // Add libraries
    const char* common_libs[] = {
        "c", "m", "pthread", "dl", "rt",
        "z", "crypto", "ssl", "curl", "sqlite3",
        "xml2", "json-c", "pcre", "readline", "ncurses",
        "gmp", "mpfr", "mpc", "isl", "cloog"
    };
    for (size_t i = 0; i < sizeof(common_libs) / sizeof(char*); i++) {
        native_linker_add_shared_lib(linker, common_libs[i]);
    }
    
    // Add paths
    native_linker_add_library_path(linker, "/usr/lib");
    native_linker_add_library_path(linker, "/usr/local/lib");
    native_linker_add_library_path(linker, "/opt/lib");
    
    // Add rpaths
    native_linker_add_rpath(linker, "$ORIGIN/../lib");
    native_linker_add_rpath(linker, "/usr/local/lib");
    
    native_linker_destroy(linker);
    
    double elapsed = timer_stop(&timer);
    printf("Total time: %.2f ms\n", elapsed);
    printf("Average per object: %.4f ms\n", elapsed / 500);
}

// ============================================================================
// Memory Usage Estimation
// ============================================================================

static void bench_memory_usage(void) {
    printf("=== Memory Usage Estimation ===\n\n");
    
    // Note: These are rough estimates based on component sizes
    size_t per_object = sizeof(char*) + 64;
    size_t per_library = sizeof(char*) + 32;
    size_t per_path = sizeof(char*) + 256;
    size_t base_overhead = 512;  // linker struct estimate
    
    printf("Approximate memory per operation:\n");
    printf("  Per object file: ~%zu bytes (path + metadata)\n", per_object);
    printf("  Per library: ~%zu bytes (name + metadata)\n", per_library);
    printf("  Per search path: ~%zu bytes (path string)\n", per_path);
    printf("\n");
    
    printf("Estimated memory for real-world scenario:\n");
    printf("  Base linker overhead: ~%zu bytes\n", base_overhead);
    printf("  500 objects: ~%zu bytes\n", 500 * per_object);
    printf("  20 libraries: ~%zu bytes\n", 20 * per_library);
    printf("  5 search paths: ~%zu bytes\n", 5 * per_path);
    size_t total = base_overhead + 500 * per_object + 20 * per_library + 5 * per_path;
    printf("  Total estimated: ~%zu bytes (~%.1f KB)\n\n", total, total / 1024.0);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("======================================\n");
    printf("    Native Linker Performance Tests   \n");
    printf("======================================\n\n");
    
    bench_creation_destruction();
    bench_configuration();
    bench_add_operations();
    bench_scaling_objects();
    bench_scaling_libraries();
    bench_scaling_paths();
    bench_lto_impact();
    bench_debug_info_impact();
    bench_security_features_impact();
    bench_diagnostics_creation();
    bench_diagnostics_operations();
    bench_real_world_scenario();
    bench_memory_usage();
    
    printf("======================================\n");
    printf("         Benchmarks Complete          \n");
    printf("======================================\n");
    
    return 0;
}
