/**
 * VJ Language Stress Tests
 * 
 * Tests system behavior under extreme conditions.
 */

#include <sys/_pthread/_pthread_t.h>
#include "../test.h"
#include "vj/arena.hpp"
#include "vj/token.hpp"
extern "C" {
#include "vj/lexer.hpp"
}


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <pthread.h>
#include <random>

// ============================================================================
// Memory Stress Tests
// ============================================================================

TEST(test_arena_large_allocation) {
    // Test allocating very large chunks
    Arena* arena = arena_create(1024);  // Start small
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Allocate increasingly large blocks
    for (size_t size = 1024; size <= 16 * static_cast<size_t>(1024) * 1024; size *= 2) {
        void* ptr = arena_alloc(arena, size);
        ASSERT(ptr != nullptr, "Should allocate large block");
        
        // Write to memory to ensure it's valid
        memset(ptr, 0xAB, size);
    }
    
    arena_destroy(arena);
}

TEST(test_arena_many_small_allocations) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Allocate many small objects
    const int count = 1000000;
    for (int i = 0; i < count; i++) {
        void const* ptr = arena_alloc(arena, 16);
        ASSERT(ptr != nullptr, "Small allocation should succeed");
    }
    
    arena_destroy(arena);
}

TEST(test_arena_mixed_allocations) {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Mix of allocation sizes
    std::random_device seed_source;
    std::mt19937 rng(seed_source());
    for (int i = 0; i < 100000; i++) {
        size_t const size = 1 + (rng() % 4096);
        void const* ptr = arena_alloc(arena, size);
        ASSERT(ptr != nullptr, "Mixed allocation should succeed");
    }
    
    arena_destroy(arena);
}

// ============================================================================
// Parser Stress Tests
// ============================================================================

TEST(test_lexer_deeply_nested_expressions) {
    Arena* arena = arena_create(64 * static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Generate deeply nested expression: ((((1+2)+3)+4)+...)
    const int depth = 1000;
    size_t const source_size = (depth * 10) + 100;
    char* source = static_cast<char*>(arena_alloc(arena, source_size));
    
    int pos = 0;
    pos += snprintf(source + pos, source_size - static_cast<size_t>(pos), "func main() { let x = ");
    
    for (int i = 0; i < depth; i++) {
        source[pos++] = '(';
    }
    pos += snprintf(source + pos, source_size - static_cast<size_t>(pos), "1");
    for (int i = 0; i < depth; i++) {
        pos += snprintf(source + pos, source_size - static_cast<size_t>(pos), "+%d)", i % 10);
    }
    (void)snprintf(source + pos, source_size - static_cast<size_t>(pos), "; }");
    
    Lexer lexer;
    lexer_init(&lexer, source);
    
    // Tokenize the deeply nested expression
    int token_count = 0;
    Token token;
    do {
        token = lexer_next_token(&lexer);
        token_count++;
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    
    ASSERT(token_count > depth * 2, "Should tokenize deeply nested expression");
    
    arena_destroy(arena);
}

TEST(test_lexer_many_functions) {
    Arena* arena = arena_create(64 * static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Generate many functions
    const int num_functions = 10000;
    size_t const source_size = static_cast<size_t>(num_functions) * 50;
    char* source = static_cast<char*>(arena_alloc(arena, source_size));
    
    int pos = 0;
    for (int i = 0; i < num_functions; i++) {
        pos += snprintf(source + pos, source_size - static_cast<size_t>(pos), "func func_%d() { let x = %d; }\n", i, i);
    }
    
    Lexer lexer;
    lexer_init(&lexer, source);

    clock_t const start = clock();
    int token_count = 0;
    Token token;
    do {
        token = lexer_next_token(&lexer);
        token_count++;
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    clock_t const end = clock();

    double const time_ms = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;
    printf("Tokenized %d functions (%d tokens) in %.2f ms\n", 
           num_functions, token_count, time_ms);
    
    // Should complete within reasonable time
    ASSERT(time_ms < 10000, "Should tokenize within 10 seconds");
    
    arena_destroy(arena);
}

TEST(test_lexer_long_identifiers) {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Generate source with very long identifiers
    size_t const id_len = 10000;
    size_t const source_size = id_len + 100;
    char* source = static_cast<char*>(arena_alloc(arena, source_size));
    
    int pos = 0;
    pos += snprintf(source + pos, source_size - static_cast<size_t>(pos), "func main() { let ");
    for (size_t i = 0; i < id_len; i++) {
        source[pos++] = static_cast<char>('a' + static_cast<int>(i % 26));
    }
    (void)snprintf(source + pos, source_size - static_cast<size_t>(pos), " = 42; }");
    
    Lexer lexer;
    lexer_init(&lexer, source);
    
    // Should handle long identifiers
    Token token;
    do {
        token = lexer_next_token(&lexer);
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    
    arena_destroy(arena);
}

TEST(test_lexer_large_file) {
    Arena* arena = arena_create(128 * static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Generate 10MB of source code
    size_t const target_size = 10 * static_cast<size_t>(1024) * 1024;
    char* source = static_cast<char*>(arena_alloc(arena, target_size + 1));
    
    size_t pos = 0;
    int func_count = 0;
    while (pos < target_size - 100) {
        int const written = snprintf(
            source + pos, target_size - pos,
            "func function_%d(x: int, y: int) -> int { return x + y * %d; }\n",
            func_count, func_count % 100);
        pos += written;
        func_count++;
    }
    source[pos] = '\0';
    
    Lexer lexer;
    lexer_init(&lexer, source);

    clock_t const start = clock();
    int token_count = 0;
    Token token;
    do {
        token = lexer_next_token(&lexer);
        token_count++;
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    clock_t const end = clock();

    double const time_ms = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;
    double const mb_per_sec = (static_cast<double>(pos) / (1024.0 * 1024.0)) /
                              (time_ms / 1000.0);

    printf("Lexed %.2f MB (%d tokens) in %.2f ms (%.2f MB/sec)\n",
           static_cast<double>(pos) / (1024.0 * 1024.0), token_count, time_ms, mb_per_sec);
    
    ASSERT(time_ms < 10000, "Should lex within 10 seconds");
    ASSERT(mb_per_sec > 10, "Should achieve >10 MB/sec");
    
    arena_destroy(arena);
}

// ============================================================================
// Concurrent Stress Tests
// ============================================================================

namespace {

typedef struct {
    int thread_id;
    int iterations;
    bool success;
} ThreadArg;

void* arena_thread_test(void* arg) {
    ThreadArg* targ = (ThreadArg*)arg;
    
    for (int i = 0; i < targ->iterations; i++) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        if (!arena) {
            targ->success = false;
            return nullptr;
        }
        
        for (int j = 0; j < 1000; j++) {
            void* ptr = arena_alloc(arena, 64);
            if (!ptr) {
                targ->success = false;
                arena_destroy(arena);
                return nullptr;
            }
            memset(ptr, targ->thread_id, 64);
        }
        
        arena_destroy(arena);
    }
    
    targ->success = true;
    return nullptr;
}

TEST(test_concurrent_arenas) {
    const int num_threads = 8;
    const int iterations = 100;
    
    pthread_t threads[8];
    ThreadArg args[8];
    
    for (int i = 0; i < num_threads; i++) {
        args[i].thread_id = i;
        args[i].iterations = iterations;
        args[i].success = false;
        pthread_create(&threads[i], nullptr, arena_thread_test, &args[i]);
    }
    
    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], nullptr);
        ASSERT(args[i].success, "Thread should succeed");
    }
}

void* lexer_thread_test(void* arg) {
    ThreadArg* targ = (ThreadArg*)arg;
    
    const char* source = "func test() { let x = 42; return x * 2; }";
    
    for (int i = 0; i < targ->iterations; i++) {
        Lexer lexer;
        lexer_init(&lexer, source);
        
        Token token;
        do {
            token = lexer_next_token(&lexer);
        } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    }
    
    targ->success = true;
    return nullptr;
}

TEST(test_concurrent_lexers) {
    const int num_threads = 8;
    const int iterations = 1000;
    
    pthread_t threads[8];
    ThreadArg args[8];

    clock_t const start = clock();

    for (int i = 0; i < num_threads; i++) {
        args[i].thread_id = i;
        args[i].iterations = iterations;
        args[i].success = false;
        pthread_create(&threads[i], nullptr, lexer_thread_test, &args[i]);
    }
    
    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], nullptr);
        ASSERT(args[i].success, "Thread should succeed");
    }

    clock_t const end = clock();
    double const time_ms = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;
    printf("Concurrent lexing: %d threads x %d iterations in %.2f ms\n",
           num_threads, iterations, time_ms);
}

// ============================================================================
// Error Handling Stress Tests
// ============================================================================

TEST(test_many_errors) {
    Arena* arena = arena_create(64 * static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");
    
    // Generate source with many syntax errors using unterminated strings
    const int num_errors = 10000;
    size_t const source_size = static_cast<size_t>(num_errors) * 25;
    char* source = static_cast<char*>(arena_alloc(arena, source_size));
    
    int pos = 0;
    for (int i = 0; i < num_errors; i++) {
        // Use ` (backtick) which is not a valid character in VJ
        pos += snprintf(source + pos, source_size - static_cast<size_t>(pos), "let `x = %d;\n", i);
    }
    
    Lexer lexer;
    lexer_init(&lexer, source);
    
    // Should handle many errors gracefully
    Token token;
    int error_count = 0;
    do {
        token = lexer_next_token(&lexer);
        if (token.type == TOKEN_ERROR) error_count++;
    } while (token.type != TOKEN_EOF);
    
    printf("Handled %d lexer errors\n", error_count);
    ASSERT(error_count > 0, "Should detect errors");
    
    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

} // namespace

int main(void) {
    printf("VJ Language Stress Tests\n");
    printf("========================\n\n");
    
    // Memory tests
    RUN_TEST(test_arena_large_allocation);
    RUN_TEST(test_arena_many_small_allocations);
    RUN_TEST(test_arena_mixed_allocations);
    
    // Lexer tests
    RUN_TEST(test_lexer_deeply_nested_expressions);
    RUN_TEST(test_lexer_many_functions);
    RUN_TEST(test_lexer_long_identifiers);
    RUN_TEST(test_lexer_large_file);
    
    // Concurrent tests
    RUN_TEST(test_concurrent_arenas);
    RUN_TEST(test_concurrent_lexers);
    
    // Error handling
    RUN_TEST(test_many_errors);
    
    TEST_SUITE_END();
}
