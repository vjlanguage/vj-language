/**
 * @file profile_llstar.cpp
 * @brief LL(*) Parser Profiler - Phase 6.2
 * 
 * Analyzes parser performance and identifies hot paths for optimization.
 * Provides detailed statistics breakdown and recommendations.
 */

#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <climits>
#include <cstring>
#include <ctime>
extern "C" {
#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/lexer.hpp"
}


// Timing utilities
static double get_time_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000000.0 + ts.tv_nsec / 1000.0;
}

typedef struct {
    const char* name;
    const char* source;
    const char* category;
} ProfileCase;

// Test cases representing different parsing patterns
static ProfileCase cases[] = {
    {"Empty Program", "", "minimal"},
    {"Empty Function", "func main() {}", "minimal"},
    {"Single Variable", "let x = 42;", "declaration"},
    {"Multiple Variables", "let x = 1; let y = 2; let z = 3;", "declaration"},
    {"Simple Expression", "let x = a + b;", "expression"},
    {"Complex Expression", "let x = (a + b) * (c - d) / (e % f);", "expression"},
    {"Nested Expressions", "let x = a + (b * (c - (d / e)));", "expression"},
    {"If Statement", "if x { let a = 1; }", "control-flow"},
    {"If-Else", "if x { let a = 1; } else { let b = 2; }", "control-flow"},
    {"Nested If", "if x { if y { if z { let a = 1; } } }", "control-flow"},
    {"While Loop", "while x < 10 { x = x + 1; }", "control-flow"},
    {"For Loop (C-style)", "for let i = 0; i < 10; i = i + 1 { }", "control-flow"},
    {"Function No Params", "func foo() { }", "function"},
    {"Function With Params", "func add(a: int, b: int) -> int { return a + b; }", "function"},
    {"Multiple Functions", "func f1() {} func f2() {} func f3() {}", "function"},
    {"Struct Definition", "struct Point { x: int; y: int; }", "type"},
    {"Enum Definition", "enum Color { Red, Green, Blue }", "type"},
};

static const int num_cases = sizeof(cases) / sizeof(cases[0]);

// Profile result
typedef struct {
    const char* name;
    const char* category;
    double parse_time_us;
    size_t memo_hits;
    size_t memo_misses;
    size_t backtrack_count;
    int max_lookahead;
    bool success;
} ProfileResult;

static void print_header(void) {
    printf("\n");
    printf("╔════════════════════════════════════════════════════════════════╗\n");
    printf("║         LL(*) Parser Performance Profiler - Phase 6.2         ║\n");
    printf("╚════════════════════════════════════════════════════════════════╝\n");
    printf("\n");
}

static void print_results_table(ProfileResult* results, int count) {
    printf("┌─────────────────────────┬──────────────┬───────────┬──────────┬────────────┬──────────┐\n");
    printf("│ Test Case               │ Category     │ Time (μs) │ Backtrack│ Memo Hit %% │ Success  │\n");
    printf("├─────────────────────────┼──────────────┼───────────┼──────────┼────────────┼──────────┤\n");
    
    for (int i = 0; i < count; i++) {
        ProfileResult* r = &results[i];
        double hit_rate = 0.0;
        size_t total_memo = r->memo_hits + r->memo_misses;
        if (total_memo > 0) {
            hit_rate = (double)r->memo_hits * 100.0 / total_memo;
        }
        
        printf("│ %-23s │ %-12s │ %9.1f │ %8zu │ %9.1f%% │ %8s │\n",
               r->name, r->category, r->parse_time_us,
               r->backtrack_count, hit_rate,
               r->success ? "✓" : "✗");
    }
    
    printf("└─────────────────────────┴──────────────┴───────────┴──────────┴────────────┴──────────┘\n");
}

static void print_category_summary(ProfileResult* results, int count) {
    printf("\n");
    printf("┌─────────────────────────────────────────────────────────────┐\n");
    printf("│                    Category Analysis                        │\n");
    printf("├──────────────┬──────────┬──────────────┬──────────────────┤\n");
    printf("│ Category     │ Avg Time │ Avg Backtrack│ Avg Memo Hit %%   │\n");
    printf("├──────────────┼──────────┼──────────────┼──────────────────┤\n");
    
    // Categories: minimal, declaration, expression, control-flow, function, type
    const char* categories[] = {"minimal", "declaration", "expression", "control-flow", "function", "type"};
    int cat_count = 6;
    
    for (int c = 0; c < cat_count; c++) {
        double total_time = 0.0;
        size_t total_backtrack = 0;
        double total_hit_rate = 0.0;
        int cat_cases = 0;
        
        for (int i = 0; i < count; i++) {
            if (strcmp(results[i].category, categories[c]) == 0 && results[i].success) {
                total_time += results[i].parse_time_us;
                total_backtrack += results[i].backtrack_count;
                
                size_t total_memo = results[i].memo_hits + results[i].memo_misses;
                if (total_memo > 0) {
                    total_hit_rate += (double)results[i].memo_hits * 100.0 / total_memo;
                }
                cat_cases++;
            }
        }
        
        if (cat_cases > 0) {
            printf("│ %-12s │ %8.1f │ %12.1f │ %15.1f%% │\n",
                   categories[c],
                   total_time / cat_cases,
                   (double)total_backtrack / cat_cases,
                   total_hit_rate / cat_cases);
        }
    }
    
    printf("└──────────────┴──────────┴──────────────┴──────────────────┘\n");
}

static void print_recommendations(ProfileResult* results, int count) {
    printf("\n");
    printf("┌─────────────────────────────────────────────────────────────┐\n");
    printf("│                    Optimization Recommendations             │\n");
    printf("└─────────────────────────────────────────────────────────────┘\n");
    printf("\n");
    
    // Find highest backtrack case
    size_t max_backtrack = 0;
    int max_backtrack_idx = -1;
    for (int i = 0; i < count; i++) {
        if (results[i].success && results[i].backtrack_count > max_backtrack) {
            max_backtrack = results[i].backtrack_count;
            max_backtrack_idx = i;
        }
    }
    
    // Find lowest memo hit rate
    double min_hit_rate = 100.0;
    int min_hit_idx = -1;
    for (int i = 0; i < count; i++) {
        if (results[i].success) {
            size_t total = results[i].memo_hits + results[i].memo_misses;
            if (total > 0) {
                double rate = (double)results[i].memo_hits * 100.0 / total;
                if (rate < min_hit_rate) {
                    min_hit_rate = rate;
                    min_hit_idx = i;
                }
            }
        }
    }
    
    printf("1. Backtracking Hot Spot:\n");
    if (max_backtrack_idx >= 0) {
        printf("   - '%s' has %zu backtracks\n", 
               results[max_backtrack_idx].name, max_backtrack);
        printf("   - Recommendation: Add DFA-based prediction for this grammar pattern\n");
    }
    printf("\n");
    
    printf("2. Memoization Efficiency:\n");
    if (min_hit_idx >= 0) {
        printf("   - '%s' has %.1f%% hit rate\n",
               results[min_hit_idx].name, min_hit_rate);
        printf("   - Recommendation: Review memoization strategy for this pattern\n");
    }
    printf("\n");
    
    printf("3. General Recommendations:\n");
    printf("   - Implement LL(1) fast path for simple cases\n");
    printf("   - Cache frequently used grammar rules\n");
    printf("   - Optimize token history management\n");
    printf("\n");
}

int main(int argc, char** argv) {
    print_header();
    
    int iterations = 100;  // Default iterations
    if (argc > 1) {
        errno = 0;
        char* end = nullptr;
        long const parsed_iterations = strtol(argv[1], &end, 10);
        if (errno != ERANGE && end != argv[1] && *end == '\0' && parsed_iterations >= 1 &&
            parsed_iterations <= INT_MAX) {
            iterations = static_cast<int>(parsed_iterations);
        }
    }
    
    printf("Configuration:\n");
    printf("  Iterations per case: %d\n", iterations);
    printf("  Test cases: %d\n", num_cases);
    printf("\n");
    
    ProfileResult* results = static_cast<ProfileResult*>(malloc(sizeof(ProfileResult) * num_cases));
    
    printf("Running profiling...\n");
    
    for (int i = 0; i < num_cases; i++) {
        Arena* arena = arena_create(1024 * 1024);
        LLStarParser* parser = llstar_parser_create(cases[i].source, arena);
        
        // Warm-up run
        llstar_parse_program(parser);
        llstar_reset(parser);
        
        // Timed runs
        double start = get_time_us();
        for (int iter = 0; iter < iterations; iter++) {
            llstar_parse_program(parser);
            llstar_reset(parser);
        }
        double end = get_time_us();
        
        // Get statistics from last run
        parser = llstar_parser_create(cases[i].source, arena);
        ASTNode* result = llstar_parse_program(parser);
        
#ifdef VJ_ENABLE_PARSER_STATS
        size_t memo_hits, backtrack;
        int max_lookahead;
        llstar_get_statistics(parser, &memo_hits, &backtrack, &max_lookahead);
        
        size_t memo_misses = 0;  // Would need to add this to statistics
#else
        size_t memo_hits = 0;
        size_t memo_misses = 0;
        size_t backtrack = 0;
        int max_lookahead = 0;
#endif
        
        results[i].name = cases[i].name;
        results[i].category = cases[i].category;
        results[i].parse_time_us = (end - start) / iterations;
        results[i].memo_hits = memo_hits;
        results[i].memo_misses = memo_misses;
        results[i].backtrack_count = backtrack;
        results[i].max_lookahead = max_lookahead;
        results[i].success = (result != nullptr && !llstar_has_errors(parser));
        
        arena_destroy(arena);
        
        printf(".");
        fflush(stdout);
    }
    
    printf(" Done!\n\n");
    
    // Print results
    print_results_table(results, num_cases);
    print_category_summary(results, num_cases);
    print_recommendations(results, num_cases);
    
    free(results);
    
    printf("\nProfiling complete!\n");
    return 0;
}
