/**
 * @file bench_llstar_perf.cpp
 * @brief LL(*) Parser Performance Analysis
 * 
 * Phase 6.2: Measure LL(*) parser performance on various code patterns
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
extern "C" {
#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/vj_grammar.hpp"
}


// Timing utilities
static double get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

typedef struct {
    const char* name;
    const char* code;
    int iterations;
} BenchCase;

// Test cases covering different parsing patterns
static BenchCase test_cases[] = {
    {
        "Empty Function",
        "func main() { }",
        5000
    },
    {
        "Simple Variable",
        "func main() {\n    let x = 42;\n}",
        4000
    },
    {
        "Multiple Variables",
        "func main() {\n    let x = 1;\n    let y = 2;\n    let z = 3;\n}",
        3000
    },
    {
        "Simple Expression",
        "func main() {\n    let x = a + b * c;\n}",
        3000
    },
    {
        "Complex Expression",
        "func main() {\n    let x = (a + b) * (c - d) / (e % f);\n}",
        2500
    },
    {
        "If Statement",
        "func main() {\n    if x == 1 {\n        let a = 1;\n    }\n}",
        2000
    },
    {
        "If-Else Statement",
        "func main() {\n    if x == 1 {\n        let a = 1;\n    } else {\n        let a = 2;\n    }\n}",
        2000
    },
    {
        "While Loop",
        "func main() {\n    while x < 10 {\n        x = x + 1;\n    }\n}",
        2000
    },
    {
        "Function with Params",
        "func add(a: int, b: int) -> int {\n    return a + b;\n}\nfunc main() { }",
        2000
    },
    {
        "Multiple Functions",
        "func foo() { }\nfunc bar() { }\nfunc baz() { }\nfunc main() { }",
        1500
    },
};

static const int num_cases = sizeof(test_cases) / sizeof(test_cases[0]);

int main(void) {
    printf("=========================================\n");
    printf("LL(*) Parser Performance Analysis\n");
    printf("Phase 6.2: Baseline Performance Metrics\n");
    printf("=========================================\n\n");
    
    double total_time = 0.0;
    int total_iterations = 0;
    int total_success = 0;
    
    printf("%-25s %10s %10s %12s %10s\n", 
           "Test Case", "Iters", "Time(ms)", "Avg(μs)", "Success");
    printf("%-25s %10s %10s %12s %10s\n",
           "-------------------------", "----------", "----------", "------------", "----------");
    
    for (int i = 0; i < num_cases; i++) {
        BenchCase* test = &test_cases[i];
        
        int success_count = 0;
        double start = get_time_ms();
        
        for (int j = 0; j < test->iterations; j++) {
            Arena* arena = arena_create(1024 * 1024);
            LLStarParser* parser = llstar_parser_create(test->code, arena);
            ASTNode* result = llstar_parse_rule(parser, RULE_PROGRAM);
            
            if (result && !llstar_has_errors(parser)) {
                success_count++;
            }
            
            arena_destroy(arena);
        }
        
        double end = get_time_ms();
        double elapsed = end - start;
        double avg_us = (elapsed * 1000.0) / test->iterations;
        
        total_time += elapsed;
        total_iterations += test->iterations;
        total_success += success_count;
        
        printf("%-25s %10d %10.2f %12.2f %9d%%\n",
               test->name, test->iterations, elapsed, avg_us, 
               (success_count * 100) / test->iterations);
    }
    
    printf("%-25s %10s %10s %12s %10s\n",
           "-------------------------", "----------", "----------", "------------", "----------");
    printf("%-25s %10d %10.2f %12.2f %9d%%\n",
           "TOTAL", total_iterations, total_time, 
           (total_time * 1000.0) / total_iterations,
           (total_success * 100) / total_iterations);
    
    printf("\n=== Performance Summary ===\n\n");
    printf("Total Parses:    %d\n", total_iterations);
    printf("Successful:      %d (%.1f%%)\n", total_success, 
           (total_success * 100.0) / total_iterations);
    printf("Total Time:      %.2f ms\n", total_time);
    printf("Average Parse:   %.2f μs\n", (total_time * 1000.0) / total_iterations);
    printf("Throughput:      %.0f parses/sec\n", 
           (total_iterations * 1000.0) / total_time);
    
    if (total_success == total_iterations) {
        printf("\n✓ EXCELLENT: 100%% success rate\n");
    } else if (total_success >= total_iterations * 0.95) {
        printf("\n✓ GOOD: >95%% success rate\n");
    } else {
        printf("\n⚠ WARNING: <95%% success rate - investigation needed\n");
    }
    
    printf("\n=== Next Steps ===\n\n");
    printf("1. Profile specific slow cases with tools/parse_profile.c\n");
    printf("2. Identify hot-path grammar rules and decisions\n");
    printf("3. Implement DFA-based prediction for expensive rules\n");
    printf("4. Consider selective memoization strategy\n");
    printf("5. Compare LL(*) runs across grammar profiles\n");
    
    printf("\n=========================================\n");
    printf("Performance Analysis Complete\n");
    printf("=========================================\n");
    
    return 0;
}
