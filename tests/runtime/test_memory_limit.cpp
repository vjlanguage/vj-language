// Test program to verify memory limit enforcement
// Compile with -L$VJ_ARTIFACT_ROOT/lib after selecting the target/configuration-owned artifact root.
// Or use as part of VJ runtime tests

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/memory.hpp"
#include "vj/runtime.hpp"


int main() {
    // Initialize runtime with 10MB limit for quick testing
    VjRuntimeConfig config = VJ_RUNTIME_DEFAULT_CONFIG;
    config.memory_limit = 10 * static_cast<size_t>(1024) * 1024;  // 10 MB

    VjRuntime* runtime = vj_runtime_init(&config);
    if (!runtime) {
        fprintf(stderr, "Failed to initialize runtime\n");
        return 1;
    }

    printf("Testing memory limit enforcement\n");
    printf("Memory limit: %zu bytes (%.1f MB)\n",
           vj_memory_get_limit(),
           static_cast<double>(vj_memory_get_limit()) / (1024.0 * 1024.0));

    // Allocate memory until we hit the limit
    size_t allocated = 0;
    size_t const chunk_size = static_cast<size_t>(1024) * 1024;  // 1 MB chunks

    for (int i = 0; i < 100; i++) {
        void* ptr = vj_alloc(chunk_size);
        if (!ptr) {
            printf("malloc failed at iteration %d\n", i);
            break;
        }

        // Touch the memory to ensure it's actually allocated (RSS)
        memset(ptr, 0xAB, chunk_size);

        allocated += chunk_size;
        size_t const rss = vj_memory_get_rss();

        printf("Iteration %d: Allocated %zu MB, RSS: %zu MB\n",
               i, allocated / (static_cast<size_t>(1024) * 1024), rss / (static_cast<size_t>(1024) * 1024));

        // Manually check limit (normally done automatically by allocator)
        vj_memory_check_limit();
    }

    printf("ERROR: Should not reach here - should be killed by memory limit!\n");

    vj_runtime_shutdown(runtime);
    return 0;
}
