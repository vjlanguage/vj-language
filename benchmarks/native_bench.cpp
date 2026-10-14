/**
 * @file native_bench.cpp
 * @brief Native Code Generation Benchmarking
 *
 * Benchmarks for measuring native code generation performance including
 * backend creation, symbol management, and code emission infrastructure.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cstdbool>
#include <cstdint>

extern "C" {
#include "vj/backend.hpp"
#include "vj/native.hpp"
}


#ifdef _WIN32
#include <windows.h>
#else
#include <sys/time.h>
#endif

// ============================================================================
// Timing Utilities
// ============================================================================

static uint64_t get_time_ns(void) {
#ifdef _WIN32
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (uint64_t)(counter.QuadPart * 1000000000ULL / freq.QuadPart);
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

static double ns_to_ms(uint64_t ns) {
    return (double)ns / 1000000.0;
}

// ============================================================================
// Benchmark Configuration
// ============================================================================

typedef struct {
    int warmup_iterations;
    int min_iterations;
    double min_time_ms;
    bool verbose;
} NativeBenchConfig;

static NativeBenchConfig default_config(void) {
    return (NativeBenchConfig){
        .warmup_iterations = 3,
        .min_iterations = 10,
        .min_time_ms = 100.0,
        .verbose = false,
    };
}

// ============================================================================
// Benchmark Results
// ============================================================================

typedef struct {
    const char* name;
    double avg_time_ms;
    double min_time_ms;
    double max_time_ms;
    int iterations;
    size_t bytes_generated;
    size_t functions_compiled;
} NativeBenchResult;

static void print_result(const NativeBenchResult* r) {
    printf("  %-40s  avg: %8.3f ms  min: %8.3f ms  max: %8.3f ms  (%d iters)\n",
           r->name, r->avg_time_ms, r->min_time_ms, r->max_time_ms, r->iterations);
    if (r->bytes_generated > 0) {
        printf("    -> %zu bytes, %zu functions\n", r->bytes_generated, r->functions_compiled);
    }
}

// ============================================================================
// Benchmark: Backend Creation
// ============================================================================

static NativeBenchResult bench_backend_creation_x86(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Backend Creation (x86_64)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    // Warmup
    for (int i = 0; i < config->warmup_iterations; i++) {
        Backend* b = backend_x86_64_create();
        if (b) backend_destroy(b);
    }
    
    // Benchmark
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        Backend* b = backend_x86_64_create();
        if (b) backend_destroy(b);
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

static NativeBenchResult bench_backend_creation_arm64(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Backend Creation (ARM64)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        Backend* b = backend_arm64_create();
        if (b) backend_destroy(b);
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        Backend* b = backend_arm64_create();
        if (b) backend_destroy(b);
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

static NativeBenchResult bench_backend_creation_bytecode(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Backend Creation (Bytecode)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        Backend* b = backend_bytecode_create();
        if (b) backend_destroy(b);
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        Backend* b = backend_bytecode_create();
        if (b) backend_destroy(b);
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

// ============================================================================
// Benchmark: Native Codegen Lifecycle
// ============================================================================

static NativeBenchResult bench_native_codegen_create(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "VjNativeCodeGen Create/Destroy" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    VjNativeConfig cfg = vj_native_default_config();
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (gen) vj_native_destroy(gen);
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (gen) vj_native_destroy(gen);
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

static NativeBenchResult bench_native_codegen_with_pic(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "VjNativeCodeGen Create (PIC enabled)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    VjNativeConfig cfg = vj_native_default_config();
    cfg.pic = true;
    cfg.opt_level = VJ_OPT_AGGRESSIVE;
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (gen) vj_native_destroy(gen);
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (gen) vj_native_destroy(gen);
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

// ============================================================================
// Benchmark: Symbol Table Operations
// ============================================================================

static NativeBenchResult bench_symbol_table_small(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Symbol Table Add (100 symbols)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    VjNativeConfig cfg = vj_native_default_config();
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (gen) {
            for (int j = 0; j < 100; j++) {
                VjNativeSymbol sym = {
                    .name = "sym",
                    .binding = VJ_BIND_GLOBAL,
                    .type = VJ_SYM_FUNC,
                    .section = VJ_SECTION_TEXT,
                    .offset = (uint64_t)(j * 64),
                    .size = 64,
                };
                vj_native_add_symbol(gen, &sym);
            }
            vj_native_destroy(gen);
        }
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (!gen) continue;
        
        uint64_t iter_start = get_time_ns();
        
        for (int j = 0; j < 100; j++) {
            char name[32];
            snprintf(name, sizeof(name), "symbol_%d", j);
            VjNativeSymbol sym = {
                .name = name,
                .binding = VJ_BIND_GLOBAL,
                .type = VJ_SYM_FUNC,
                .section = VJ_SECTION_TEXT,
                .offset = (uint64_t)(j * 64),
                .size = 64,
            };
            vj_native_add_symbol(gen, &sym);
        }
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
        
        vj_native_destroy(gen);
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

static NativeBenchResult bench_symbol_table_large(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Symbol Table Add (1000 symbols)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    VjNativeConfig cfg = vj_native_default_config();
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (!gen) continue;
        
        uint64_t iter_start = get_time_ns();
        
        for (int j = 0; j < 1000; j++) {
            char name[32];
            snprintf(name, sizeof(name), "symbol_%d", j);
            VjNativeSymbol sym = {
                .name = name,
                .binding = VJ_BIND_GLOBAL,
                .type = VJ_SYM_FUNC,
                .section = VJ_SECTION_TEXT,
                .offset = (uint64_t)(j * 64),
                .size = 64,
            };
            vj_native_add_symbol(gen, &sym);
        }
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
        
        vj_native_destroy(gen);
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

static NativeBenchResult bench_symbol_lookup(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Symbol Lookup (500 lookups)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    VjNativeConfig cfg = vj_native_default_config();
    
    // Create a gen with symbols
    VjNativeCodeGen* gen = vj_native_create(&cfg);
    if (!gen) return result;
    
    for (int j = 0; j < 500; j++) {
        char name[32];
        snprintf(name, sizeof(name), "symbol_%d", j);
        VjNativeSymbol sym = {
            .name = name,
            .binding = VJ_BIND_GLOBAL,
            .type = VJ_SYM_FUNC,
            .section = VJ_SECTION_TEXT,
            .offset = (uint64_t)(j * 64),
            .size = 64,
        };
        vj_native_add_symbol(gen, &sym);
    }
    
    // Warmup
    for (int i = 0; i < config->warmup_iterations; i++) {
        for (int j = 0; j < 500; j++) {
            char name[32];
            snprintf(name, sizeof(name), "symbol_%d", j);
            vj_native_find_symbol(gen, name);
        }
    }
    
    // Benchmark
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        for (int j = 0; j < 500; j++) {
            char name[32];
            snprintf(name, sizeof(name), "symbol_%d", j);
            vj_native_find_symbol(gen, name);
        }
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    vj_native_destroy(gen);
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

// ============================================================================
// Benchmark: Backend Registry
// ============================================================================

static NativeBenchResult bench_backend_registry(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Backend Registry Lookup (5 backends)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    backend_registry_init();
    
    const char* names[] = { "bytecode", "x86_64", "arm64", "riscv64", "c" };
    size_t num_names = sizeof(names) / sizeof(names[0]);
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        for (size_t j = 0; j < num_names; j++) {
            Backend* b = backend_registry_find(names[j]);
            if (b) backend_destroy(b);
        }
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        for (size_t j = 0; j < num_names; j++) {
            Backend* b = backend_registry_find(names[j]);
            if (b) backend_destroy(b);
        }
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    backend_registry_shutdown();
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

static NativeBenchResult bench_backend_registry_list(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Backend Registry List All" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    backend_registry_init();
    
    BackendRegistryEntry entries[16];
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        backend_registry_list(entries, 16);
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        backend_registry_list(entries, 16);
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    backend_registry_shutdown();
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

// ============================================================================
// Benchmark: Host Target Detection
// ============================================================================

static NativeBenchResult bench_host_target_detection(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Host Target Detection" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        VjTargetTriple triple = vj_native_host_target();
        (void)triple;
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        VjTargetTriple triple = vj_native_host_target();
        (void)triple;
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

// ============================================================================
// Benchmark: Relocation Operations
// ============================================================================

static NativeBenchResult bench_relocations(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Add Relocations (500 relocs)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    VjNativeConfig cfg = vj_native_default_config();
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        VjNativeCodeGen* gen = vj_native_create(&cfg);
        if (!gen) continue;
        
        uint64_t iter_start = get_time_ns();
        
        for (int j = 0; j < 500; j++) {
            VjRelocation reloc = {
                .type = VJ_RELOC_REL32,
                .section = VJ_SECTION_TEXT,
                .offset = (uint64_t)(j * 16),
                .addend = -4,
                .symbol_index = (uint32_t)(j % 100),
            };
            vj_native_add_relocation(gen, &reloc);
        }
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
        
        vj_native_destroy(gen);
    }
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

// ============================================================================
// Benchmark: Section Operations
// ============================================================================

static NativeBenchResult bench_section_access(const NativeBenchConfig* config) {
    NativeBenchResult result = { .name = "Section Access (all sections)" };
    
    uint64_t total_ns = 0;
    uint64_t min_ns = UINT64_MAX;
    uint64_t max_ns = 0;
    int iterations = 0;
    
    VjNativeConfig cfg = vj_native_default_config();
    VjNativeCodeGen* gen = vj_native_create(&cfg);
    if (!gen) return result;
    
    for (int i = 0; i < config->warmup_iterations; i++) {
        for (int s = 0; s < VJ_SECTION_COUNT; s++) {
            vj_native_get_section(gen, (VjSectionType)s);
        }
    }
    
    while (iterations < config->min_iterations || ns_to_ms(total_ns) < config->min_time_ms) {
        uint64_t iter_start = get_time_ns();
        
        for (int s = 0; s < VJ_SECTION_COUNT; s++) {
            vj_native_get_section(gen, (VjSectionType)s);
        }
        
        uint64_t iter_ns = get_time_ns() - iter_start;
        total_ns += iter_ns;
        if (iter_ns < min_ns) min_ns = iter_ns;
        if (iter_ns > max_ns) max_ns = iter_ns;
        iterations++;
    }
    
    vj_native_destroy(gen);
    
    result.avg_time_ms = ns_to_ms(total_ns) / iterations;
    result.min_time_ms = ns_to_ms(min_ns);
    result.max_time_ms = ns_to_ms(max_ns);
    result.iterations = iterations;
    
    return result;
}

// ============================================================================
// Main Benchmark Runner
// ============================================================================

int main(int argc, char** argv) {
    printf("\n");
    printf("==========================================================\n");
    printf("       VJ Language Native Code Generation Benchmarks\n");
    printf("==========================================================\n\n");
    
    NativeBenchConfig config = default_config();
    
    // Check for verbose flag
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            config.verbose = true;
        }
    }
    
    NativeBenchResult results[16];
    int num_results = 0;
    
    // Backend Creation
    printf("Running: Backend Creation Benchmarks\n");
    results[num_results++] = bench_backend_creation_x86(&config);
    results[num_results++] = bench_backend_creation_arm64(&config);
    results[num_results++] = bench_backend_creation_bytecode(&config);
    
    // Native Codegen
    printf("Running: Native Codegen Lifecycle Benchmarks\n");
    results[num_results++] = bench_native_codegen_create(&config);
    results[num_results++] = bench_native_codegen_with_pic(&config);
    
    // Symbol Table
    printf("Running: Symbol Table Benchmarks\n");
    results[num_results++] = bench_symbol_table_small(&config);
    results[num_results++] = bench_symbol_table_large(&config);
    results[num_results++] = bench_symbol_lookup(&config);
    
    // Registry
    printf("Running: Backend Registry Benchmarks\n");
    results[num_results++] = bench_backend_registry(&config);
    results[num_results++] = bench_backend_registry_list(&config);
    
    // Host Detection
    printf("Running: Target Detection Benchmarks\n");
    results[num_results++] = bench_host_target_detection(&config);
    
    // Relocations
    printf("Running: Relocation Benchmarks\n");
    results[num_results++] = bench_relocations(&config);
    
    // Sections
    printf("Running: Section Access Benchmarks\n");
    results[num_results++] = bench_section_access(&config);
    
    // Print Results
    printf("\n");
    printf("==========================================================\n");
    printf("                       Results\n");
    printf("==========================================================\n\n");
    
    for (int i = 0; i < num_results; i++) {
        print_result(&results[i]);
    }
    
    printf("\n");
    printf("==========================================================\n");
    printf("                    Benchmark Complete\n");
    printf("==========================================================\n\n");
    
    return 0;
}
