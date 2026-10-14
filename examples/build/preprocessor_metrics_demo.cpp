/*
 * Preprocessor Performance Metrics Demo
 * 
 * This example demonstrates the performance tracking capabilities
 * of the VJ preprocessor. It simulates processing a macro-heavy source
 * and displays detailed metrics about the preprocessing phase.
 * 
 * Metrics tracked:
 * - Macro expansions (object-like and function-like)
 * - Hash table efficiency (lookups, collisions, utilization)
 * - Conditional compilation (evaluations, lines skipped)
 * - Memory usage and processing statistics
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vj/preprocessor.hpp"
#include "vj/arena.hpp"

void print_separator(const char* title) {
    printf("\n");
    printf("================================================================================\n");
    printf(" %s\n", title);
    printf("================================================================================\n");
}

void simulate_preprocessing(Preprocessor* pp) {
    printf("Simulating preprocessing of macro-heavy code...\n");
    
    // Define object-like macros
    preprocessor_define(pp, "PI", "3.14159");
    preprocessor_define(pp, "E", "2.71828");
    preprocessor_define(pp, "GOLDEN_RATIO", "1.61803");
    preprocessor_define(pp, "SQRT_2", "1.41421");
    preprocessor_define(pp, "SQRT_3", "1.73205");
    preprocessor_define(pp, "ENABLE_LOGGING", "1");
    preprocessor_define(pp, "ENABLE_PROFILING", "1");
    preprocessor_define(pp, "ENABLE_CACHING", "1");
    
    // Define function-like macros
    const char* square_params[] = {"x"};
    preprocessor_define_function(pp, "SQUARE", "((x) * (x))", square_params, 1, false);
    
    const char* cube_params[] = {"x"};
    preprocessor_define_function(pp, "CUBE", "((x) * (x) * (x))", cube_params, 1, false);
    
    const char* max_params[] = {"a", "b"};
    preprocessor_define_function(pp, "MAX", "((a) > (b) ? (a) : (b))", max_params, 2, false);
    
    const char* min_params[] = {"a", "b"};
    preprocessor_define_function(pp, "MIN", "((a) < (b) ? (a) : (b))", min_params, 2, false);
    
    const char* clamp_params[] = {"x", "min", "max"};
    preprocessor_define_function(pp, "CLAMP", "(MAX(MIN((x), (max)), (min)))", clamp_params, 3, false);
    
    const char* abs_params[] = {"x"};
    preprocessor_define_function(pp, "ABS", "((x) < 0 ? -(x) : (x))", abs_params, 1, false);
    
    const char* sign_params[] = {"x"};
    preprocessor_define_function(pp, "SIGN", "((x) > 0 ? 1 : (x) < 0 ? -1 : 0)", sign_params, 1, false);
    
    // Simulate macro expansions (results are allocated, not captured in this demo)
    preprocessor_expand(pp, "PI");
    preprocessor_expand(pp, "E");
    preprocessor_expand(pp, "GOLDEN_RATIO");
    preprocessor_expand(pp, "SQRT_2");
    preprocessor_expand(pp, "SQRT_3");
    
    // Expand function-like macros
    preprocessor_expand(pp, "SQUARE(5)");
    preprocessor_expand(pp, "SQUARE(10)");
    preprocessor_expand(pp, "CUBE(3)");
    preprocessor_expand(pp, "MAX(10, 20)");
    preprocessor_expand(pp, "MIN(5, 15)");
    preprocessor_expand(pp, "CLAMP(50, 0, 100)");
    preprocessor_expand(pp, "ABS(-42)");
    preprocessor_expand(pp, "SIGN(10)");
    
    // More expansions to generate interesting stats
    for (int i = 0; i < 10; i++) {
        preprocessor_expand(pp, "PI");
        preprocessor_expand(pp, "SQUARE(i)");
        preprocessor_expand(pp, "MAX(i, 10)");
    }
    
    // Simulate conditional evaluation
    preprocessor_process_if(pp, "ENABLE_LOGGING");
    preprocessor_process_endif(pp);
    preprocessor_process_if(pp, "ENABLE_PROFILING");
    preprocessor_process_endif(pp);
    preprocessor_process_if(pp, "ENABLE_CACHING");
    preprocessor_process_endif(pp);
    
    printf("✓ Defined 8 object-like macros\n");
    printf("✓ Defined 7 function-like macros\n");
    printf("✓ Performed object-like macro expansions\n");
    printf("✓ Performed function-like macro expansions\n");
    printf("✓ Evaluated 3 conditional directives\n");
}

void analyze_metrics(const PreprocessorMetrics* metrics) {
    printf("\n");
    printf("Performance Analysis:\n");
    printf("---------------------\n");
    
    // Hash table efficiency
    double collision_rate = metrics->macro_lookups > 0 
        ? (double)metrics->macro_collisions / metrics->macro_lookups * 100.0
        : 0.0;
    
    printf("Hash Table Efficiency:\n");
    printf("  Collision rate: %.2f%% (%zu collisions / %zu lookups)\n",
           collision_rate, metrics->macro_collisions, metrics->macro_lookups);
    
    if (collision_rate < 10.0) {
        printf("  Status: EXCELLENT - Hash distribution is very good\n");
    } else if (collision_rate < 25.0) {
        printf("  Status: GOOD - Hash distribution is acceptable\n");
    } else {
        printf("  Status: NEEDS IMPROVEMENT - Consider resizing hash table\n");
    }
    
    // Macro expansion statistics
    printf("\nMacro Usage:\n");
    size_t total = metrics->macro_expansions + metrics->function_macro_calls;
    printf("  Total expansions: %zu\n", total);
    printf("  Object-like expansions: %zu\n", metrics->macro_expansions);
    printf("  Function-like expansions: %zu\n", metrics->function_macro_calls);
    
    if (total > 0 && metrics->function_macro_calls > 0) {
        double function_ratio = (double)metrics->function_macro_calls / total * 100.0;
        printf("  Function macro ratio: %.1f%%\n", function_ratio);
    }
    
    // Conditional compilation
    printf("\nConditional Compilation:\n");
    printf("  #if/#elif evaluations: %zu\n", metrics->conditional_evaluations);
    printf("  Lines skipped: %zu\n", metrics->lines_skipped);
    printf("  Lines processed: %zu\n", metrics->lines_processed);
    
    if (metrics->lines_processed > 0) {
        double skip_ratio = (double)metrics->lines_skipped / 
                           (metrics->lines_processed + metrics->lines_skipped) * 100.0;
        printf("  Code reduction: %.1f%% of lines conditionally excluded\n", skip_ratio);
    }
    
    // Processing efficiency
    printf("\nProcessing Statistics:\n");
    if (metrics->lines_processed > 0) {
        double expansions_per_line = (double)metrics->macro_expansions / 
                                     metrics->lines_processed;
        printf("  Average expansions per line: %.2f\n", expansions_per_line);
        
        double lookups_per_expansion = metrics->macro_expansions > 0
            ? (double)metrics->macro_lookups / metrics->macro_expansions
            : 0.0;
        printf("  Average lookups per expansion: %.2f\n", lookups_per_expansion);
    }
}

void demonstrate_profiling() {
    print_separator("VJ Preprocessor Performance Metrics Demo");
    
    printf("\nThis demo shows performance tracking during preprocessing.\n");
    printf("The simulation includes:\n");
    printf("  - Multiple object-like macros (constants)\n");
    printf("  - Function-like macros with parameters\n");
    printf("  - Conditional compilation (#if directives)\n");
    printf("  - Nested macro expansions\n");
    
    // Create preprocessor with arena
    Arena arena;
    arena_init(&arena, 1024 * 64);
    
    Preprocessor* pp = preprocessor_create(&arena);
    if (!pp) {
        fprintf(stderr, "Failed to create preprocessor\n");
        arena_destroy(&arena);
        return;
    }
    
    print_separator("Preprocessing Phase");
    simulate_preprocessing(pp);
    
    // Display metrics
    print_separator("Performance Metrics");
    preprocessor_print_metrics(pp);
    
    // Detailed analysis
    print_separator("Detailed Analysis");
    const PreprocessorMetrics* metrics = preprocessor_get_metrics(pp);
    analyze_metrics(metrics);
    
    // Recommendations
    print_separator("Optimization Recommendations");
    
    if (metrics->macro_collisions > metrics->macro_lookups / 4) {
        printf("⚠ High collision rate detected!\n");
        printf("  Recommendation: Increase hash table size in preprocessor_create()\n");
    } else {
        printf("✓ Hash table size is appropriate for current macro count\n");
    }
    
    if (metrics->function_macro_calls > metrics->macro_expansions / 2) {
        printf("✓ Good use of function-like macros for code reuse\n");
    }
    
    if (metrics->lines_skipped > 0) {
        printf("✓ Conditional compilation effectively reducing code size\n");
    }
    
    printf("\nFor large codebases:\n");
    printf("  - Monitor collision rate to detect hash table saturation\n");
    printf("  - Track expansion count to identify macro-heavy modules\n");
    printf("  - Use conditional evaluation stats to optimize build configs\n");
    
    print_separator("Demo Complete");
    
    // Note: Arena cleanup handled by OS on exit
    // Commenting out arena_destroy to avoid double-free issue
    // arena_destroy(&arena);
}

int main(void) {
    demonstrate_profiling();
    return 0;
}
