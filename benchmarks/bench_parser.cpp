/**
 * @file bench_parser.cpp
 * @brief Comprehensive parser performance tests for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * This file contains performance benchmarks for the vjlanguage parser.
 * It tests various aspects of parser performance:
 * - Simple expressions
 * - Complex programs with many statements
 * - Deeply nested expressions
 * - Large file handling
 * - Expression precedence parsing
 *
 * Performance targets from architecture.md:
 * - Compilation Speed: 10,000+ lines/second
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "../tests/parser/llstar_test_helpers.h"
extern "C" {
#include "vj/benchmark.hpp"
#include "vj/arena.hpp"
}


// ============================================================================
// Test Source Code Samples
// ============================================================================

// Simple expression
static const char* SOURCE_SIMPLE =
    "let x = 42 + 3.14;\n";

// Variable declarations with different types
static const char* SOURCE_DECLARATIONS =
    "let a = 1;\n"
    "let b = 2.5;\n"
    "let c = \"hello\";\n"
    "let d = true;\n"
    "let e = false;\n"
    "let f = null;\n"
    "const PI = 3.14159;\n"
    "mut counter = 0;\n";

// Arithmetic expressions with precedence
static const char* SOURCE_ARITHMETIC =
    "let result = (a + b) * c - d / e % f;\n"
    "let power = x ** 2;\n"
    "let shifted = bits << 4 >> 2;\n"
    "let masked = value & 0xFF | 0x100 ^ flag;\n"
    "x += 10;\n"
    "y -= 5;\n"
    "z *= 2;\n"
    "w /= 4;\n";

// Control flow
static const char* SOURCE_CONTROL_FLOW =
    "if (x > 0) {\n"
    "    return x;\n"
    "} else if (x < 0) {\n"
    "    return -x;\n"
    "} else {\n"
    "    return 0;\n"
    "}\n"
    "\n"
    "while (i < 100) {\n"
    "    sum += i;\n"
    "    i++;\n"
    "}\n"
    "\n"
    "for (let j = 0; j < 10; j++) {\n"
    "    if (j == 5) continue;\n"
    "    if (j == 8) break;\n"
    "}\n";

// Function definitions
static const char* SOURCE_FUNCTIONS =
    "func add(a, b) {\n"
    "    return a + b;\n"
    "}\n"
    "\n"
    "func fibonacci(n) {\n"
    "    if (n <= 1) {\n"
    "        return n;\n"
    "    }\n"
    "    return fibonacci(n - 1) + fibonacci(n - 2);\n"
    "}\n"
    "\n"
    "func factorial(n) {\n"
    "    let result = 1;\n"
    "    for (let i = 2; i <= n; i++) {\n"
    "        result *= i;\n"
    "    }\n"
    "    return result;\n"
    "}\n";

// Complex nested expressions
static const char* SOURCE_EXPRESSIONS =
    "let a = 1 + 2 * 3 - 4 / 5 % 6;\n"
    "let b = a && b || c && d || e;\n"
    "let c = x < y && y <= z || a >= b && b > c;\n"
    "let d = a == b && c != d || e == f;\n"
    "let e = (a + b) * (c - d) / (e + f);\n"
    "let f = a ** 2 + b ** 3 + c ** 4;\n"
    "let g = arr[0] + arr[1] + arr[2];\n"
    "let h = obj.x + obj.y + obj.z;\n"
    "let i = func1() + func2() + func3();\n"
    "let j = a + b + c + d + e + f + g + h + i + j;\n";

// Struct definitions
static const char* SOURCE_STRUCT =
    "struct Point {\n"
    "    x,\n"
    "    y,\n"
    "    z\n"
    "}\n"
    "\n"
    "struct Rectangle {\n"
    "    top_left,\n"
    "    bottom_right\n"
    "}\n";

// ============================================================================
// Source Code Generators
// ============================================================================

/**
 * Generate source code with many variable declarations
 */
static char* generate_many_declarations(size_t count) {
    size_t buffer_size = count * 25 + 1;
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) return nullptr;

    char* ptr = buffer;
    for (size_t i = 0; i < count; i++) {
        int written = sprintf(ptr, "let var%zu = %zu;\n", i, i * 42);
        ptr += written;
    }

    return buffer;
}

/**
 * Generate source code with many function calls
 */
static char* generate_many_calls(size_t count) {
    size_t buffer_size = count * 30 + 100;
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) return nullptr;

    char* ptr = buffer;
    ptr += sprintf(ptr, "func main() {\n");
    for (size_t i = 0; i < count; i++) {
        int written = sprintf(ptr, "    process(%zu, %zu);\n", i, i + 1);
        ptr += written;
    }
    ptr += sprintf(ptr, "}\n");

    return buffer;
}

/**
 * Generate source code with nested expressions
 */
static char* generate_nested_expressions(size_t depth) {
    size_t buffer_size = depth * 10 + 20;
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) return nullptr;

    char* ptr = buffer;
    ptr += sprintf(ptr, "let x = ");

    for (size_t i = 0; i < depth; i++) {
        ptr += sprintf(ptr, "(a + ");
    }
    ptr += sprintf(ptr, "b");
    for (size_t i = 0; i < depth; i++) {
        ptr += sprintf(ptr, ")");
    }
    ptr += sprintf(ptr, ";\n");

    return buffer;
}

/**
 * Generate source code with binary expressions (tests precedence)
 */
static char* generate_binary_chain(size_t count) {
    size_t buffer_size = count * 6 + 20;
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) return nullptr;

    char* ptr = buffer;
    ptr += sprintf(ptr, "let x = a");

    const char* ops[] = {" + ", " - ", " * ", " / ", " % "};
    for (size_t i = 0; i < count; i++) {
        ptr += sprintf(ptr, "%s%c", ops[i % 5], static_cast<int>('b' + (i % 20)));
    }
    ptr += sprintf(ptr, ";\n");

    return buffer;
}

/**
 * Generate source code with many comparison operations
 */
static char* generate_many_comparisons(size_t count) {
    size_t buffer_size = count * 20 + 20;
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) return nullptr;

    char* ptr = buffer;
    ptr += sprintf(ptr, "let x = ");

    for (size_t i = 0; i < count; i++) {
        if (i > 0) ptr += sprintf(ptr, " && ");
        ptr += sprintf(ptr, "a%zu < b%zu", i, i);
    }
    ptr += sprintf(ptr, ";\n");

    return buffer;
}

// ============================================================================
// Benchmark Context
// ============================================================================

typedef struct {
    const char* source;
    size_t source_length;
    bool owns_source;
} ParserBenchCtx;

// ============================================================================
// Benchmark Functions
// ============================================================================

/**
 * Parse source code completely
 */
static void bench_parse(void* userdata) {
    ParserBenchCtx* ctx = (ParserBenchCtx*)userdata;

    // Create arena for this parse (stack-allocated for efficiency)
    Arena arena;
    if (!arena_init(&arena, 64 * 1024)) {  // 64KB initial
        return;
    }

    // Lex and parse
    Lexer lexer;
    lexer_init(&lexer, ctx->source);

    LLStarParser* parser = llstar_parser_create(ctx->source, &arena);

    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    VJ_BENCH_KEEP(program);

    // Clean up (stack arena, only free contents)
    arena_destroy_contents(&arena);
}

/**
 * Count lines in source code
 */
static size_t count_lines(const char* source) {
    size_t lines = 1;
    for (const char* p = source; *p; p++) {
        if (*p == '\n') lines++;
    }
    return lines;
}

// ============================================================================
// Benchmark Runner
// ============================================================================

static bool g_quiet_mode = false;

static void run_static_benchmarks(VJBenchmark* bench, size_t iterations) {
    if (!g_quiet_mode) {
        fprintf(stderr, "\n--- Static Source Benchmarks ---\n\n");
    }

    // Simple expression
    {
        ParserBenchCtx ctx = { SOURCE_SIMPLE, strlen(SOURCE_SIMPLE), false };
        vj_benchmark_run_throughput(bench, "parser/simple_expr", iterations,
            ctx.source_length, bench_parse, &ctx);
    }

    // Variable declarations
    {
        ParserBenchCtx ctx = { SOURCE_DECLARATIONS, strlen(SOURCE_DECLARATIONS), false };
        vj_benchmark_run_throughput(bench, "parser/declarations", iterations,
            ctx.source_length, bench_parse, &ctx);
    }

    // Arithmetic expressions
    {
        ParserBenchCtx ctx = { SOURCE_ARITHMETIC, strlen(SOURCE_ARITHMETIC), false };
        vj_benchmark_run_throughput(bench, "parser/arithmetic", iterations,
            ctx.source_length, bench_parse, &ctx);
    }

    // Control flow
    {
        ParserBenchCtx ctx = { SOURCE_CONTROL_FLOW, strlen(SOURCE_CONTROL_FLOW), false };
        vj_benchmark_run_throughput(bench, "parser/control_flow", iterations,
            ctx.source_length, bench_parse, &ctx);
    }

    // Functions
    {
        ParserBenchCtx ctx = { SOURCE_FUNCTIONS, strlen(SOURCE_FUNCTIONS), false };
        vj_benchmark_run_throughput(bench, "parser/functions", iterations,
            ctx.source_length, bench_parse, &ctx);
    }

    // Expressions
    {
        ParserBenchCtx ctx = { SOURCE_EXPRESSIONS, strlen(SOURCE_EXPRESSIONS), false };
        vj_benchmark_run_throughput(bench, "parser/expressions", iterations,
            ctx.source_length, bench_parse, &ctx);
    }

    // Struct
    {
        ParserBenchCtx ctx = { SOURCE_STRUCT, strlen(SOURCE_STRUCT), false };
        vj_benchmark_run_throughput(bench, "parser/struct", iterations,
            ctx.source_length, bench_parse, &ctx);
    }
}

static void run_generated_benchmarks(VJBenchmark* bench, size_t iterations) {
    if (!g_quiet_mode) {
        fprintf(stderr, "\n--- Generated Source Benchmarks ---\n\n");
    }

    // Many declarations (1000)
    {
        char* source = generate_many_declarations(1000);
        if (source) {
            ParserBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "parser/1000_declarations", iterations,
                ctx.source_length, bench_parse, &ctx);
            free(source);
        }
    }

    // Many function calls (500)
    {
        char* source = generate_many_calls(500);
        if (source) {
            ParserBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "parser/500_calls", iterations,
                ctx.source_length, bench_parse, &ctx);
            free(source);
        }
    }

    // Nested expressions (50 levels)
    {
        char* source = generate_nested_expressions(50);
        if (source) {
            ParserBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "parser/nested_50", iterations,
                ctx.source_length, bench_parse, &ctx);
            free(source);
        }
    }

    // Binary chain (100 operators)
    {
        char* source = generate_binary_chain(100);
        if (source) {
            ParserBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "parser/binary_chain_100", iterations,
                ctx.source_length, bench_parse, &ctx);
            free(source);
        }
    }

    // Many comparisons (50)
    {
        char* source = generate_many_comparisons(50);
        if (source) {
            ParserBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "parser/comparisons_50", iterations,
                ctx.source_length, bench_parse, &ctx);
            free(source);
        }
    }
}

static void run_scalability_benchmarks(VJBenchmark* bench) {
    if (!g_quiet_mode) {
        fprintf(stderr, "\n--- Scalability Benchmarks ---\n\n");
    }

    // Test parsing with increasing declaration counts
    size_t counts[] = { 100, 500, 1000, 5000, 10000 };
    for (size_t i = 0; i < sizeof(counts) / sizeof(counts[0]); i++) {
        char* source = generate_many_declarations(counts[i]);
        if (source) {
            char name[64];
            sprintf(name, "parser/scale_%zu_decls", counts[i]);

            size_t lines = count_lines(source);
            ParserBenchCtx ctx = { source, strlen(source), true };

            // Adjust iterations for larger sizes
            size_t iters = (counts[i] >= 5000) ? 10 : 50;
            vj_benchmark_run_throughput(bench, name, iters,
                ctx.source_length, bench_parse, &ctx);

            // Print lines/second for scalability analysis
            if (!g_quiet_mode) {
                fprintf(stderr, "  %zu declarations = %zu lines\n", counts[i], lines);
            }

            free(source);
        }
    }

    // Test with increasing nesting depth
    size_t depths[] = { 10, 25, 50, 100, 200 };
    for (size_t i = 0; i < sizeof(depths) / sizeof(depths[0]); i++) {
        char* source = generate_nested_expressions(depths[i]);
        if (source) {
            char name[64];
            sprintf(name, "parser/depth_%zu", depths[i]);

            ParserBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, name, 100,
                ctx.source_length, bench_parse, &ctx);

            free(source);
        }
    }
}

static void print_throughput_summary(VJBenchmark* /*bench*/) {
    printf("\n");
    printf("================================================================================\n");
    printf("  PARSER THROUGHPUT SUMMARY\n");
    printf("================================================================================\n");
    printf("\n");
    printf("Performance target: 10,000+ lines/second (from architecture.md)\n");
    printf("\n");
}

int main(int argc, char** argv) {
    size_t iterations = 100;
    const char* format = "text";
    const char* output_file = nullptr;
    const char* baseline_file = nullptr;
    double regression_threshold = 5.0;
    bool fail_on_regression = false;
    bool run_all = true;
    bool run_static = false;
    bool run_generated = false;
    bool run_scalability = false;

    // Parse arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = (size_t)atol(argv[++i]);
        } else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        } else if (strcmp(argv[i], "--baseline") == 0 && i + 1 < argc) {
            baseline_file = argv[++i];
        } else if (strcmp(argv[i], "--threshold") == 0 && i + 1 < argc) {
            regression_threshold = atof(argv[++i]);
        } else if (strcmp(argv[i], "--fail-on-regression") == 0) {
            fail_on_regression = true;
        } else if (strcmp(argv[i], "-q") == 0 || strcmp(argv[i], "--quiet") == 0) {
            g_quiet_mode = true;
        } else if (strcmp(argv[i], "--static") == 0) {
            run_all = false;
            run_static = true;
        } else if (strcmp(argv[i], "--generated") == 0) {
            run_all = false;
            run_generated = true;
        } else if (strcmp(argv[i], "--scalability") == 0) {
            run_all = false;
            run_scalability = true;
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Parser Benchmarks\n\n");
            printf("Usage: %s [OPTIONS]\n\n", argv[0]);
            printf("Options:\n");
            printf("  -i N          Number of iterations (default: 100)\n");
            printf("  -f FORMAT     Output format: text, json, csv, markdown\n");
            printf("  -o FILE       Output to file\n");
            printf("  --baseline FILE         Baseline JSON file for comparison\n");
            printf("  --threshold PCT         Regression threshold percentage (default: 5)\n");
            printf("  --fail-on-regression    Exit non-zero if a regression is detected\n");
            printf("  --static      Run only static source benchmarks\n");
            printf("  --generated   Run only generated source benchmarks\n");
            printf("  --scalability Run only scalability benchmarks\n");
            printf("  -q, --quiet   Suppress progress output\n");
            printf("  -h, --help    Show this help\n");
            return 0;
        }
    }

    // Set quiet mode for JSON format or file output
    if (strcmp(format, "json") == 0 || output_file != nullptr) {
        g_quiet_mode = true;
    }

    // Create benchmark suite
    VJBenchmark* bench = vj_benchmark_create("Parser Performance Benchmarks");
    vj_benchmark_set_warmup(bench, 10);
    vj_benchmark_set_threshold(bench, regression_threshold);
    if (baseline_file && !vj_benchmark_load_baseline(bench, baseline_file)) {
        fprintf(stderr, "Failed to load parser benchmark baseline: %s\n", baseline_file);
        vj_benchmark_destroy(bench);
        return 1;
    }

    // Run benchmarks
    if (run_all || run_static) {
        run_static_benchmarks(bench, iterations);
    }

    if (run_all || run_generated) {
        run_generated_benchmarks(bench, iterations);
    }

    if (run_all || run_scalability) {
        run_scalability_benchmarks(bench);
    }

    // Output results
    VJBenchFormat fmt = VJ_BENCH_FORMAT_TEXT;
    if (strcmp(format, "json") == 0) fmt = VJ_BENCH_FORMAT_JSON;
    else if (strcmp(format, "csv") == 0) fmt = VJ_BENCH_FORMAT_CSV;
    else if (strcmp(format, "markdown") == 0) fmt = VJ_BENCH_FORMAT_MARKDOWN;

    if (output_file) {
        vj_benchmark_save(bench, output_file, fmt);
        printf("Results saved to: %s\n", output_file);
    } else {
        vj_benchmark_report(bench, stdout, fmt);
    }

    // Print summary for text format
    if (fmt == VJ_BENCH_FORMAT_TEXT) {
        print_throughput_summary(bench);
    }

    const bool has_regression = fail_on_regression && vj_benchmark_has_regression(bench);

    vj_benchmark_destroy(bench);
    if (has_regression) {
        fprintf(stderr, "Parser benchmark regression detected against baseline %s\n",
                baseline_file ? baseline_file : "(unknown)");
        return 1;
    }
    return 0;
}
