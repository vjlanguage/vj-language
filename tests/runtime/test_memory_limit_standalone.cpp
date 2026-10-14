// Simple standalone test for memory limit

#include <mach/task_info.h>
#include <mach/message.h>
#include <mach/task.h>
#include <mach/mach_init.h>
#include <mach/kern_return.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Platform-specific includes for RSS tracking
#if defined(__APPLE__) || defined(__MACH__)
#elif defined(__linux__)
// Linux uses /proc/self/statm, no additional includes needed
#elif defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#include <psapi.h>
#endif

static size_t g_memory_limit = 10 * static_cast<size_t>(1024) * 1024;  // 10 MB for testing

static size_t get_rss(void) {
#if defined(__APPLE__) || defined(__MACH__)
    struct mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, 
                  (task_info_t)&info, &count) == KERN_SUCCESS) {
        return (size_t)info.resident_size;
    }
    return 0;
#elif defined(__linux__)
    FILE* fp = fopen("/proc/self/statm", "r");
    if (!fp) return 0;
    
    unsigned long rss_pages = 0;
    if (fscanf(fp, "%*u %lu", &rss_pages) == 1) {
        fclose(fp);
        return rss_pages * 4096;
    }
    fclose(fp);
    return 0;
#else
    return 0;
#endif
}

static void check_limit(void) {
    size_t const rss = get_rss();
    if (rss > g_memory_limit) {
        printf("\n[VJ Runtime] Memory limit exceeded: %zu bytes (limit: %zu bytes)\n",
                rss, g_memory_limit);
        printf("[VJ Runtime] Terminating process to prevent system instability.\n");
        fflush(stdout);
        exit(137); // NOLINT(concurrency-mt-unsafe): intentional fail-fast test exit.
    }
}

int main() {
    printf("Testing memory limit enforcement\n");
    printf("Memory limit: %zu bytes (%.1f MB)\n", 
           g_memory_limit, static_cast<double>(g_memory_limit) / (1024.0 * 1024.0));

    size_t const initial_rss = get_rss();
    printf("Initial RSS: %.2f MB\n",
           static_cast<double>(initial_rss) / (1024.0 * 1024.0));

    size_t const chunk_size = static_cast<size_t>(1024) * 1024;  // 1 MB
    void* chunks[100];
    int num_chunks = 0;
    
    for (int i = 0; i < 100; i++) {
        chunks[i] = malloc(chunk_size);
        if (!chunks[i]) {
            printf("malloc failed at iteration %d\n", i);
            break;
        }
        
        // Touch memory to force RSS allocation
        memset(chunks[i], 0xAB, chunk_size);
        num_chunks++;

        size_t const rss = get_rss();
        printf("Iteration %2d: RSS = %.2f MB\n", i,
               static_cast<double>(rss) / (1024.0 * 1024.0));
        
        check_limit();
    }
    
    printf("\nERROR: Should not reach here - should be killed by memory limit!\n");
    
    // Cleanup
    for (int i = 0; i < num_chunks; i++) {
        free(chunks[i]);
    }
    
    return 0;
}
