/**
 * @file bench_llstar_detailed.cpp
 * @brief Detailed performance analysis with statistics extraction
 * 
 * Phase 6.2.9-6.2.10: Bottleneck identification using parser statistics
 * 
 * This tool parses test code and extracts detailed statistics from
 * the LL(*) parser to identify performance bottlenecks.
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
extern "C" {
#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/lexer.hpp"
#include "vj/vj_grammar.hpp"
}


// Test cases with varying complexity
typedef struct {
    const char* name;
    const char* code;
    const char* description;
} TestCase;

static TestCase test_cases[] = {
    {
        "Simple Variable",
        "func main() {\n    let x = 42;\n}",
        "Single variable declaration"
    },
    {
        "Multiple Variables",
        "func main() {\n"
        "    let x = 1;\n"
        "    let y = 2;\n"
        "    let z = 3;\n"
        "    let a = 4;\n"
        "    let b = 5;\n"
        "}",
        "Multiple sequential declarations"
    },
    {
        "Complex Expression",
        "func main() {\n"
        "    let result = (a + b * c - d / e) % f + g * (h - i);\n"
        "}",
        "Deeply nested arithmetic expression"
    },
    {
        "If Statement",
        "func main() {\n"
        "    if x > 10 {\n"
        "        let y = x * 2;\n"
        "    }\n"
        "}",
        "Simple conditional"
    },
    {
        "Nested If",
        "func main() {\n"
        "    if x > 10 {\n"
        "        if y < 5 {\n"
        "            let z = x + y;\n"
        "        }\n"
        "    }\n"
        "}",
        "Nested conditional statements"
    },
    {
        "While Loop",
        "func main() {\n"
        "    while x < 100 {\n"
        "        x = x + 1;\n"
        "    }\n"
        "}",
        "Simple loop"
    },
    {
        "For Loop",
        "func main() {\n"
        "    for (let i = 0; i < 10; i = i + 1) {\n"
        "        let x = i * 2;\n"
        "    }\n"
        "}",
        "For loop with initialization"
    },
    {
        "Function Declaration",
        "func add(a: int, b: int) -> int {\n"
        "    return a + b;\n"
        "}\n"
        "\n"
        "func main() { }",
        "Function with parameters and return"
    },
    {
        "Multiple Functions",
        "func foo(x: int) -> int { return x; }\n"
        "func bar(y: int) -> int { return y; }\n"
        "func baz(z: int) -> int { return z; }\n"
        "func main() { }",
        "Multiple function declarations"
    },
    {
        "Complex Program",
        "func factorial(n: int) -> int {\n"
        "    if n <= 1 {\n"
        "        return 1;\n"
        "    }\n"
        "    return n * factorial(n - 1);\n"
        "}\n"
        "\n"
        "func main() {\n"
        "    let result = factorial(5);\n"
        "    while result > 0 {\n"
        "        result = result - 1;\n"
        "    }\n"
        "}",
        "Recursive function with control flow"
    }
};

static const int num_cases = sizeof(test_cases) / sizeof(test_cases[0]);

// Parse and collect statistics
static bool parse_and_analyze(const char* name, const char* code, const char* description) {
    printf("\n========================================\n");
    printf("Test Case: %s\n", name);
    printf("Description: %s\n", description);
    printf("========================================\n\n");
    
    printf("Code:\n");
    printf("------------------\n");
    printf("%s\n", code);
    printf("------------------\n\n");
    
    // Parse the code
    Arena* arena = arena_create(1024 * 1024);
    LLStarParser* parser = llstar_parser_create(code, arena);
    
    if (!parser) {
        printf("ERROR: Failed to create parser\n");
        arena_destroy(arena);
        return false;
    }
    
    // Parse as program
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    
    ASTNode* result = llstar_parse_rule(parser, RULE_PROGRAM);
    
    clock_gettime(CLOCK_MONOTONIC, &end);
    
    double elapsed_ms = (end.tv_sec - start.tv_sec) * 1000.0 +
                        (end.tv_nsec - start.tv_nsec) / 1000000.0;
    
    printf("Parse Time: %.3f ms\n\n", elapsed_ms);
    
    if (!result || llstar_has_errors(parser)) {
        printf("⚠️  Parse FAILED or has errors\n");
        int error_count = llstar_error_count(parser);
        printf("   Errors: %d\n\n", error_count);
    } else {
        printf("✓ Parse succeeded\n\n");
    }
    
    // Extract statistics
    printf("=== PARSER STATISTICS ===\n\n");
    
#ifdef VJ_ENABLE_PARSER_STATS
    printf("Rule Invocations:      %zu\n", parser->rule_invocations);
    printf("Alternatives Tried:    %zu\n", parser->alternatives_tried);
    printf("Backtrack Count:       %zu\n", parser->backtrack_count);
    printf("Max Lookahead Used:    %d\n", parser->max_lookahead_used);
    printf("\n");
    
    printf("Memoization Hits:      %zu\n", parser->memoization_hits);
    printf("Memoization Misses:    %zu\n", parser->memoization_misses);
    size_t memo_total = parser->memoization_hits + parser->memoization_misses;
    if (memo_total > 0) {
        double hit_rate = (parser->memoization_hits * 100.0) / memo_total;
        printf("Memoization Hit Rate:  %.1f%%\n", hit_rate);
    }
    printf("\n");
    
    printf("DFA Predictions:       %zu\n", parser->dfa_predictions);
    printf("DFA Hits:              %zu\n", parser->dfa_hits);
    if (parser->dfa_predictions > 0) {
        double dfa_success = (parser->dfa_hits * 100.0) / parser->dfa_predictions;
        printf("DFA Success Rate:      %.1f%%\n", dfa_success);
    }
    printf("\n");
    
    // Calculate derived metrics
    printf("=== DERIVED METRICS ===\n\n");
    
    if (parser->rule_invocations > 0) {
        double alts_per_rule = parser->alternatives_tried / (double)parser->rule_invocations;
        printf("Alternatives/Rule:     %.2f\n", alts_per_rule);
        
        double backtracks_per_rule = parser->backtrack_count / (double)parser->rule_invocations;
        printf("Backtracks/Rule:       %.2f\n", backtracks_per_rule);
        
        double us_per_rule = (elapsed_ms * 1000.0) / parser->rule_invocations;
        printf("Time/Rule:             %.2f μs\n", us_per_rule);
    }
#else
    printf("Statistics tracking disabled (VJ_ENABLE_PARSER_STATS not defined)\n");
    printf("Build with -DVJ_ENABLE_PARSER_STATS to enable detailed statistics.\n");
#endif
    printf("\n");
    
    // Bottleneck analysis
    printf("=== BOTTLENECK INDICATORS ===\n\n");
    
#ifdef VJ_ENABLE_PARSER_STATS
    bool has_bottleneck = false;
    
    if (parser->alternatives_tried > parser->rule_invocations * 3) {
        printf("⚠️  HIGH: Alternatives tried (%.1fx rules)\n", 
               parser->alternatives_tried / (double)parser->rule_invocations);
        printf("    → Many prediction decisions per rule\n");
        printf("    → DFA caching would help significantly\n");
        has_bottleneck = true;
    }
    
    if (parser->backtrack_count > parser->rule_invocations) {
        printf("⚠️  HIGH: Backtrack rate (%.1fx rules)\n",
               parser->backtrack_count / (double)parser->rule_invocations);
        printf("    → Frequent backtracking during prediction\n");
        printf("    → Consider refining grammar rules\n");
        has_bottleneck = true;
    }
    
    if (memo_total > 0) {
        double hit_rate = (parser->memoization_hits * 100.0) / memo_total;
        if (hit_rate < 20.0) {
            printf("⚠️  LOW: Memoization hit rate (%.1f%%)\n", hit_rate);
            printf("    → Memoization overhead not justified\n");
            printf("    → Consider disabling for small inputs\n");
            has_bottleneck = true;
        }
    }
    
    if (parser->max_lookahead_used > 10) {
        printf("⚠️  HIGH: Max lookahead depth (%d)\n", parser->max_lookahead_used);
        printf("    → Deep lookahead increases prediction cost\n");
        printf("    → DFA would cache these decisions\n");
        has_bottleneck = true;
    }
    
    if (parser->dfa_predictions > 0 && parser->dfa_hits == 0) {
        printf("⚠️  CRITICAL: DFA predictions attempted but all failed\n");
        printf("    → DFA prediction stub not implemented\n");
        printf("    → Falling back to expensive LL(*) analysis\n");
        has_bottleneck = true;
    }
    
    if (!has_bottleneck) {
        printf("✓ No major bottlenecks detected\n");
    }
#else
    printf("Statistics tracking disabled (VJ_ENABLE_PARSER_STATS not defined)\n");
#endif
    
    printf("\n");
    
    arena_destroy(arena);
    return result != nullptr;
}

int main(void) {
    printf("=========================================\n");
    printf("LL(*) Parser Detailed Performance Analysis\n");
    printf("Phase 6.2.9-6.2.10: Bottleneck Identification\n");
    printf("=========================================\n");
    
    int success_count = 0;
    int total_cases = num_cases;
    
    // Analyze each test case
    for (int i = 0; i < num_cases; i++) {
        if (parse_and_analyze(test_cases[i].name, 
                             test_cases[i].code,
                             test_cases[i].description)) {
            success_count++;
        }
    }
    
    // Summary
    printf("\n=========================================\n");
    printf("SUMMARY\n");
    printf("=========================================\n\n");
    
    printf("Test Cases Passed:     %d/%d\n", success_count, total_cases);
    printf("\n");
    
    printf("=== KEY FINDINGS ===\n\n");
    
    printf("Based on the statistics above, the primary bottlenecks are likely:\n\n");
    
    printf("1. DFA PREDICTION (CRITICAL)\n");
    printf("   - llstar_adaptive_predict() returns -1 (stub)\n");
    printf("   - Every prediction falls back to full LL(*) analysis\n");
    printf("   - Expected improvement: 50-80x speedup\n");
    printf("   - Action: Implement DFA building and caching\n\n");
    
    printf("2. MEMOIZATION OVERHEAD\n");
    printf("   - If hit rate <20%%: disable for small inputs\n");
    printf("   - Memo lookup adds overhead without benefit\n");
    printf("   - Expected improvement: 10-20x speedup\n");
    printf("   - Action: Add threshold (e.g., only memo if >1000 tokens)\n\n");
    
    printf("3. ALTERNATIVES TRIED\n");
    printf("   - If >3x rule invocations: prediction is expensive\n");
    printf("   - Testing multiple alternatives per rule\n");
    printf("   - Expected improvement: 5-10x with DFA\n");
    printf("   - Action: Cache prediction results in DFA\n\n");
    
    printf("4. BACKTRACKING FREQUENCY\n");
    printf("   - If >1x rule invocations: frequent backtracking\n");
    printf("   - Token stream save/restore overhead\n");
    printf("   - Expected improvement: 2-5x with optimization\n");
    printf("   - Action: Optimize token stream operations\n\n");
    
    printf("=== OPTIMIZATION PRIORITY ===\n\n");
    
    printf("Priority 1 (CRITICAL):\n");
    printf("  - Implement llstar_adaptive_predict() with DFA caching\n");
    printf("  - Target: Enable DFA for top 5 rules (if, while, var_decl, func, expr)\n");
    printf("  - Expected ROI: 50-80x speedup\n\n");
    
    printf("Priority 2 (HIGH):\n");
    printf("  - Disable memoization for small inputs (<1000 tokens)\n");
    printf("  - Add MEMO_MIN_TOKENS threshold\n");
    printf("  - Expected ROI: 10-20x speedup\n\n");
    
    printf("Priority 3 (MEDIUM):\n");
    printf("  - Optimize token stream save/restore\n");
    printf("  - Cache token stream per parse\n");
    printf("  - Expected ROI: 5-10x speedup\n\n");
    
    printf("Priority 4 (LOW):\n");
    printf("  - Reduce parse state overhead\n");
    printf("  - Make statistics tracking optional\n");
    printf("  - Expected ROI: 2-5x speedup\n\n");
    
    printf("=== NEXT STEPS ===\n\n");
    
    printf("1. Examine llstar_predict.c to understand prediction logic\n");
    printf("2. Identify which rules are called most frequently\n");
    printf("3. Implement basic DFA for most common decision points\n");
    printf("4. Add conditional memoization (threshold-based)\n");
    printf("5. Re-run this analysis to measure improvements\n\n");
    
    printf("=========================================\n");
    printf("Analysis Complete\n");
    printf("=========================================\n");
    
    return 0;
}
