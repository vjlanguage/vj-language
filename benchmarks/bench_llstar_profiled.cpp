/**
 * @file bench_llstar_profiled.cpp
 * @brief Detailed profiling of LL(*) parser performance
 * 
 * Phase 6.2.9-6.2.10: Identify bottlenecks and hot-path decision points
 * 
 * This enhanced benchmark uses the VJ profiler to identify:
 * 1. Function-level hotspots
 * 2. Grammar rule decision overhead
 * 3. Memoization effectiveness
 * 4. Token stream overhead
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
#include "vj/profiler.hpp"
}


// Test case from benchmark
static const char* TEST_CODE = 
    "func main() {\n"
    "    let x = 42;\n"
    "    let y = x + 10;\n"
    "    if y > 50 {\n"
    "        let z = y * 2;\n"
    "    }\n"
    "    while x < 100 {\n"
    "        x = x + 1;\n"
    "    }\n"
    "}\n"
    "\n"
    "func add(a: int, b: int) -> int {\n"
    "    return a + b;\n"
    "}";

static const int ITERATIONS = 500;

// Statistics tracking
typedef struct {
    uint64_t parse_calls;
    uint64_t predict_calls;
    uint64_t memo_lookups;
    uint64_t memo_hits;
    uint64_t token_stream_creates;
    uint64_t backtrack_count;
    uint64_t dfa_builds;
    uint64_t total_lookahead_depth;
} ParserStats;

static ParserStats g_stats = {};

// Wrapper functions to inject profiling
extern ASTNode* llstar_parse_rule_internal(LLStarParser* parser, int rule_id);

// Parse with profiling
static ASTNode* parse_with_profiling(LLStarParser* parser, int rule_id) {
    VJ_PROFILE_FUNCTION();
    
    vj_profiler_start(vj_profiler_global(), "llstar_parse_rule");
    ASTNode* result = llstar_parse_rule(parser, rule_id);
    vj_profiler_stop(vj_profiler_global(), "llstar_parse_rule");
    
    g_stats.parse_calls++;
    
    return result;
}

// Helper to extract parser internal statistics
static void extract_parser_stats(LLStarParser* parser) {
    // Note: This requires accessing parser internals
    // In production, parser should expose statistics API
    
    // For now, we'll track what we can externally
    // and recommend adding instrumentation
}

int main(void) {
    printf("=========================================\n");
    printf("LL(*) Parser Profiling Analysis\n");
    printf("Phase 6.2.9-6.2.10: Bottleneck Identification\n");
    printf("=========================================\n\n");
    
    printf("Test Code:\n");
    printf("------------------------------------------\n");
    printf("%s\n", TEST_CODE);
    printf("------------------------------------------\n\n");
    
    // Reset profiler
    vj_profiler_global_reset();
    
    // Warmup run
    printf("Running warmup...\n");
    {
        Arena* arena = arena_create(1024 * 1024);
        LLStarParser* parser = llstar_parser_create(TEST_CODE, arena);
        ASTNode* result = llstar_parse_rule(parser, RULE_PROGRAM);
        arena_destroy(arena);
        
        if (!result) {
            printf("ERROR: Warmup parse failed!\n");
            return 1;
        }
    }
    
    // Profiled runs
    printf("Running %d iterations with profiling...\n\n", ITERATIONS);
    
    double start_time = clock() / (double)CLOCKS_PER_SEC;
    
    for (int i = 0; i < ITERATIONS; i++) {
        Arena* arena = arena_create(1024 * 1024);
        
        vj_profiler_start(vj_profiler_global(), "total_parse");
        
        vj_profiler_start(vj_profiler_global(), "parser_create");
        LLStarParser* parser = llstar_parser_create(TEST_CODE, arena);
        vj_profiler_stop(vj_profiler_global(), "parser_create");
        
        vj_profiler_start(vj_profiler_global(), "parse_program");
        ASTNode* result = llstar_parse_rule(parser, RULE_PROGRAM);
        vj_profiler_stop(vj_profiler_global(), "parse_program");
        
        vj_profiler_stop(vj_profiler_global(), "total_parse");
        
        if (!result) {
            printf("ERROR: Parse failed at iteration %d\n", i);
            arena_destroy(arena);
            break;
        }
        
        extract_parser_stats(parser);
        arena_destroy(arena);
    }
    
    double end_time = clock() / (double)CLOCKS_PER_SEC;
    double total_seconds = end_time - start_time;
    
    printf("Completed %d iterations in %.2f seconds\n", ITERATIONS, total_seconds);
    printf("Average: %.2f ms per parse\n\n", (total_seconds * 1000.0) / ITERATIONS);
    
    // Print profiler report
    printf("=========================================\n");
    printf("PROFILER REPORT\n");
    printf("=========================================\n\n");
    
    vj_profiler_report(vj_profiler_global(), stdout, VJ_PROFILE_FORMAT_TEXT);
    
    printf("\n=========================================\n");
    printf("PARSER STATISTICS\n");
    printf("=========================================\n\n");
    
    printf("Parse Calls:           %lu\n", g_stats.parse_calls);
    printf("Predict Calls:         %lu\n", g_stats.predict_calls);
    printf("Memo Lookups:          %lu\n", g_stats.memo_lookups);
    printf("Memo Hits:             %lu (%.1f%%)\n", 
           g_stats.memo_hits,
           g_stats.memo_lookups > 0 ? (g_stats.memo_hits * 100.0 / g_stats.memo_lookups) : 0.0);
    printf("Token Stream Creates:  %lu\n", g_stats.token_stream_creates);
    printf("Backtrack Count:       %lu\n", g_stats.backtrack_count);
    printf("DFA Builds:            %lu\n", g_stats.dfa_builds);
    
    if (g_stats.predict_calls > 0) {
        printf("Avg Lookahead Depth:   %.1f\n", 
               g_stats.total_lookahead_depth / (double)g_stats.predict_calls);
    }
    
    printf("\n=========================================\n");
    printf("BOTTLENECK ANALYSIS\n");
    printf("=========================================\n\n");
    
    // Analysis based on profiler results
    printf("Key Findings:\n\n");
    
    printf("1. PARSE OVERHEAD\n");
    printf("   Total parse time includes all parser operations.\n");
    printf("   Look for functions consuming >10%% of total time.\n\n");
    
    printf("2. PREDICTION OVERHEAD\n");
    printf("   If prediction takes >30%% of parse time, DFA optimization critical.\n\n");
    
    printf("3. MEMOIZATION EFFICIENCY\n");
    if (g_stats.memo_lookups > 0) {
        double hit_rate = (g_stats.memo_hits * 100.0) / g_stats.memo_lookups;
        if (hit_rate < 20.0) {
            printf("   ⚠ Low hit rate (%.1f%%) - consider disabling for small inputs\n\n", hit_rate);
        } else if (hit_rate > 50.0) {
            printf("   ✓ Good hit rate (%.1f%%) - memoization effective\n\n", hit_rate);
        } else {
            printf("   → Moderate hit rate (%.1f%%) - tune table size\n\n", hit_rate);
        }
    } else {
        printf("   ℹ Memoization not tracked - add instrumentation\n\n");
    }
    
    printf("4. TOKEN STREAM OVERHEAD\n");
    printf("   If token stream creates == iterations (%d), good.\n", ITERATIONS);
    printf("   If >> iterations, excessive token stream creation.\n\n");
    
    printf("=========================================\n");
    printf("RECOMMENDATIONS\n");
    printf("=========================================\n\n");
    
    printf("Based on profiling results, prioritize:\n\n");
    
    printf("HIGH PRIORITY:\n");
    printf("- [ ] Functions taking >10%% total time\n");
    printf("- [ ] Rules with >1000 prediction calls\n");
    printf("- [ ] Memoization if hit rate <20%%\n\n");
    
    printf("MEDIUM PRIORITY:\n");
    printf("- [ ] Token stream if creates >%d\n", ITERATIONS * 2);
    printf("- [ ] DFA for top 5 hottest rules\n");
    printf("- [ ] Backtracking if count >%d\n", ITERATIONS * 10);
    printf("\n");
    
    printf("LOW PRIORITY:\n");
    printf("- [ ] Parser creation overhead\n");
    printf("- [ ] Arena allocation patterns\n\n");
    
    printf("=========================================\n");
    printf("NEXT STEPS\n");
    printf("=========================================\n\n");
    
    printf("1. Review profiler report above\n");
    printf("2. Identify top 3 functions by time\n");
    printf("3. Add instrumentation to llstar_parser.c:\n");
    printf("   - Count predict calls per rule\n");
    printf("   - Track memo table statistics\n");
    printf("   - Measure DFA prediction time\n");
    printf("4. Re-run with VJ_TRACE_DECISIONS=1\n");
    printf("5. Implement optimizations for hot paths\n\n");
    
    return 0;
}
