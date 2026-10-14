/**
 * @file bench_lexer.cpp
 * @brief Comprehensive lexer performance tests for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This file contains performance benchmarks for the vjlanguage lexer.
 * It tests various aspects of lexer performance:
 * - Simple expressions
 * - Complex programs
 * - Large file handling
 * - Unicode identifiers
 * - Numeric literals
 * - String handling
 * - Comment processing
 * - Error recovery
 * 
 * Performance targets from architecture.md:
 * - Compilation Speed: 10,000+ lines/second
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "vj/benchmark.hpp"
#include "vj/lexer.hpp"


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

// Arithmetic expressions
static const char* SOURCE_ARITHMETIC =
    "let result = (a + b) * c - d / e % f;\n"
    "let power = x ** 2;\n"
    "let shifted = bits << 4 >> 2;\n"
    "let masked = value & 0xFF | 0x100 ^ flag;\n"
    "x += 10; y -= 5; z *= 2; w /= 4;\n";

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
    "    process(j);\n"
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

// Complex nested structures
static const char* SOURCE_NESTED =
    "func processMatrix(matrix) {\n"
    "    for (let i = 0; i < matrix.rows; i++) {\n"
    "        for (let j = 0; j < matrix.cols; j++) {\n"
    "            if (matrix[i][j] > 0) {\n"
    "                while (matrix[i][j] > threshold) {\n"
    "                    matrix[i][j] = transform(matrix[i][j]);\n"
    "                }\n"
    "            } else {\n"
    "                matrix[i][j] = default_value;\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "    return matrix;\n"
    "}\n";

// String literals with escapes
static const char* SOURCE_STRINGS =
    "let simple = \"hello world\";\n"
    "let escaped = \"line1\\nline2\\ttabbed\";\n"
    "let quoted = \"she said \\\"hello\\\"\";\n"
    "let unicode = \"日本語テスト\";\n"
    "let emoji = \"🎉 celebration 🎊\";\n"
    "let path = \"C:\\\\Users\\\\name\";\n"
    "let mixed = \"value: \\x41\\x42\\x43\";\n";

// Numeric literals
static const char* SOURCE_NUMBERS =
    "let integer = 42;\n"
    "let negative = -17;\n"
    "let float_val = 3.14159;\n"
    "let scientific = 1.23e-4;\n"
    "let hex = 0xFF;\n"
    "let binary = 0b1010;\n"
    "let octal = 0o755;\n"
    "let underscore = 1_000_000;\n"
    "let big_float = 1.7976931348623157e+308;\n";

// Comments
static const char* SOURCE_COMMENTS =
    "// Single line comment\n"
    "let x = 1; // inline comment\n"
    "/* Multi-line\n"
    "   comment */\n"
    "let y = /* inline block */ 2;\n"
    "// /* nested comment start\n"
    "let z = 3;\n"
    "// */\n";

// Operators (comprehensive)
static const char* SOURCE_OPERATORS =
    "a + b - c * d / e % f\n"
    "x ** y\n"
    "a == b != c < d > e <= f >= g\n"
    "p && q || !r\n"
    "m & n | o ^ ~p\n"
    "x << 2 >> 3\n"
    "a = b += c -= d *= e /= f %= g\n"
    "++i --j\n"
    "obj.field arr[idx]\n"
    "ptr->member\n"
    "scope::name\n"
    "cond ? yes : no\n"
    "@decorator\n";

// Keywords (all)
static const char* SOURCE_KEYWORDS =
    "if else elif while for break continue return\n"
    "func struct enum interface type\n"
    "let mut const\n"
    "true false null undefined\n"
    "import export from as\n"
    "try catch finally throw\n"
    "typeof instanceof new delete\n"
    "this super\n";

// Complex program (realistic)
static const char* SOURCE_COMPLEX =
    "// Binary search implementation\n"
    "func binarySearch(arr, target) {\n"
    "    let left = 0;\n"
    "    let right = arr.length - 1;\n"
    "    \n"
    "    while (left <= right) {\n"
    "        let mid = left + (right - left) / 2;\n"
    "        \n"
    "        if (arr[mid] == target) {\n"
    "            return mid;\n"
    "        } else if (arr[mid] < target) {\n"
    "            left = mid + 1;\n"
    "        } else {\n"
    "            right = mid - 1;\n"
    "        }\n"
    "    }\n"
    "    \n"
    "    return -1;\n"
    "}\n"
    "\n"
    "// Quick sort implementation\n"
    "func quickSort(arr, low, high) {\n"
    "    if (low < high) {\n"
    "        let pivot = partition(arr, low, high);\n"
    "        quickSort(arr, low, pivot - 1);\n"
    "        quickSort(arr, pivot + 1, high);\n"
    "    }\n"
    "}\n"
    "\n"
    "func partition(arr, low, high) {\n"
    "    let pivot = arr[high];\n"
    "    let i = low - 1;\n"
    "    \n"
    "    for (let j = low; j < high; j++) {\n"
    "        if (arr[j] <= pivot) {\n"
    "            i++;\n"
    "            swap(arr, i, j);\n"
    "        }\n"
    "    }\n"
    "    \n"
    "    swap(arr, i + 1, high);\n"
    "    return i + 1;\n"
    "}\n";

// ============================================================================
// Source Code Generators
// ============================================================================

/**
 * Generate source code with many variable declarations
 */
static char* generate_many_declarations(size_t count) {
    // Each declaration is about 20 chars: "let varXXXXX = XXXXX;\n"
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
    // Each level adds about 5 chars: "(a + "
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
 * Generate source code with long identifiers
 */
static char* generate_long_identifiers(size_t id_length, size_t count) {
    size_t buffer_size = count * (id_length + 20) + 1;
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) return nullptr;
    
    char* identifier = (char*)malloc(id_length + 1);
    if (!identifier) {
        free(buffer);
        return nullptr;
    }
    
    // Create long identifier
    for (size_t i = 0; i < id_length; i++) {
        identifier[i] = 'a' + (i % 26);
    }
    identifier[id_length] = '\0';
    
    char* ptr = buffer;
    for (size_t i = 0; i < count; i++) {
        int written = sprintf(ptr, "let %s%zu = %zu;\n", identifier, i, i);
        ptr += written;
    }
    
    free(identifier);
    return buffer;
}

/**
 * Generate source code with many comments
 */
static char* generate_many_comments(size_t count) {
    size_t buffer_size = count * 50 + 1;
    char* buffer = (char*)malloc(buffer_size);
    if (!buffer) return nullptr;
    
    char* ptr = buffer;
    for (size_t i = 0; i < count; i++) {
        int written = sprintf(ptr, "// Comment number %zu with some text\n", i);
        ptr += written;
    }
    
    return buffer;
}

// ============================================================================
// Benchmark Context
// ============================================================================

typedef struct {
    const char* source;
    size_t source_length;
    bool owns_source;  // true if source should be freed
} LexerBenchCtx;

// ============================================================================
// Benchmark Functions
// ============================================================================

/**
 * Tokenize source code completely
 */
static void bench_tokenize(void* userdata) {
    LexerBenchCtx* ctx = (LexerBenchCtx*)userdata;
    Lexer lexer;
    lexer_init(&lexer, ctx->source);
    
    size_t token_count = 0;
    while (!lexer_is_at_end(&lexer)) {
        Token t = lexer_next_token(&lexer);
        token_count++;
        VJ_BENCH_KEEP(t);
        if (t.type == TOKEN_EOF) break;
    }
    VJ_BENCH_KEEP(token_count);
}

/**
 * Count tokens in source code
 */
static size_t count_tokens(const char* source) {
    Lexer lexer;
    lexer_init(&lexer, source);
    
    size_t count = 0;
    while (!lexer_is_at_end(&lexer)) {
        Token t = lexer_next_token(&lexer);
        count++;
        if (t.type == TOKEN_EOF) break;
    }
    return count;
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

// Global flag for quiet mode (JSON output)
static bool g_quiet_mode = false;

static void run_static_benchmarks(VJBenchmark* bench, size_t iterations) {
    if (!g_quiet_mode) {
        fprintf(stderr, "\n--- Static Source Benchmarks ---\n\n");
    }
    
    // Simple expression
    {
        LexerBenchCtx ctx = { SOURCE_SIMPLE, strlen(SOURCE_SIMPLE), false };
        vj_benchmark_run_throughput(bench, "lexer/simple_expr", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Variable declarations
    {
        LexerBenchCtx ctx = { SOURCE_DECLARATIONS, strlen(SOURCE_DECLARATIONS), false };
        vj_benchmark_run_throughput(bench, "lexer/declarations", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Arithmetic expressions
    {
        LexerBenchCtx ctx = { SOURCE_ARITHMETIC, strlen(SOURCE_ARITHMETIC), false };
        vj_benchmark_run_throughput(bench, "lexer/arithmetic", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Control flow
    {
        LexerBenchCtx ctx = { SOURCE_CONTROL_FLOW, strlen(SOURCE_CONTROL_FLOW), false };
        vj_benchmark_run_throughput(bench, "lexer/control_flow", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Functions
    {
        LexerBenchCtx ctx = { SOURCE_FUNCTIONS, strlen(SOURCE_FUNCTIONS), false };
        vj_benchmark_run_throughput(bench, "lexer/functions", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Nested structures
    {
        LexerBenchCtx ctx = { SOURCE_NESTED, strlen(SOURCE_NESTED), false };
        vj_benchmark_run_throughput(bench, "lexer/nested", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Strings
    {
        LexerBenchCtx ctx = { SOURCE_STRINGS, strlen(SOURCE_STRINGS), false };
        vj_benchmark_run_throughput(bench, "lexer/strings", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Numbers
    {
        LexerBenchCtx ctx = { SOURCE_NUMBERS, strlen(SOURCE_NUMBERS), false };
        vj_benchmark_run_throughput(bench, "lexer/numbers", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Comments
    {
        LexerBenchCtx ctx = { SOURCE_COMMENTS, strlen(SOURCE_COMMENTS), false };
        vj_benchmark_run_throughput(bench, "lexer/comments", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Operators
    {
        LexerBenchCtx ctx = { SOURCE_OPERATORS, strlen(SOURCE_OPERATORS), false };
        vj_benchmark_run_throughput(bench, "lexer/operators", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Keywords
    {
        LexerBenchCtx ctx = { SOURCE_KEYWORDS, strlen(SOURCE_KEYWORDS), false };
        vj_benchmark_run_throughput(bench, "lexer/keywords", iterations,
            ctx.source_length, bench_tokenize, &ctx);
    }
    
    // Complex program
    {
        LexerBenchCtx ctx = { SOURCE_COMPLEX, strlen(SOURCE_COMPLEX), false };
        vj_benchmark_run_throughput(bench, "lexer/complex_program", iterations,
            ctx.source_length, bench_tokenize, &ctx);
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
            LexerBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "lexer/1000_declarations", iterations,
                ctx.source_length, bench_tokenize, &ctx);
            free(source);
        }
    }
    
    // Many function calls (1000)
    {
        char* source = generate_many_calls(1000);
        if (source) {
            LexerBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "lexer/1000_calls", iterations,
                ctx.source_length, bench_tokenize, &ctx);
            free(source);
        }
    }
    
    // Deep nesting (100 levels)
    {
        char* source = generate_nested_expressions(100);
        if (source) {
            LexerBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "lexer/nested_100", iterations,
                ctx.source_length, bench_tokenize, &ctx);
            free(source);
        }
    }
    
    // Long identifiers (100 chars, 100 declarations)
    {
        char* source = generate_long_identifiers(100, 100);
        if (source) {
            LexerBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "lexer/long_identifiers", iterations,
                ctx.source_length, bench_tokenize, &ctx);
            free(source);
        }
    }
    
    // Many comments (1000)
    {
        char* source = generate_many_comments(1000);
        if (source) {
            LexerBenchCtx ctx = { source, strlen(source), true };
            vj_benchmark_run_throughput(bench, "lexer/1000_comments", iterations,
                ctx.source_length, bench_tokenize, &ctx);
            free(source);
        }
    }
}

static void run_scalability_benchmarks(VJBenchmark* bench) {
    if (!g_quiet_mode) {
        fprintf(stderr, "\n--- Scalability Benchmarks ---\n\n");
    }
    
    // Test with increasing sizes
    size_t sizes[] = { 100, 500, 1000, 5000, 10000 };
    size_t num_sizes = sizeof(sizes) / sizeof(sizes[0]);
    
    for (size_t i = 0; i < num_sizes; i++) {
        char name[64];
        char* source = generate_many_declarations(sizes[i]);
        if (source) {
            snprintf(name, sizeof(name), "lexer/scale_%zu_decls", sizes[i]);
            LexerBenchCtx ctx = { source, strlen(source), true };
            // Fewer iterations for larger inputs
            size_t iters = sizes[i] > 1000 ? 10 : 100;
            vj_benchmark_run_throughput(bench, name, iters,
                ctx.source_length, bench_tokenize, &ctx);
            free(source);
        }
    }
}

static void print_throughput_summary(VJBenchmark* bench) {
    printf("\n═══════════════════════════════════════════════════════════════════════\n");
    printf("  Performance Summary\n");
    printf("═══════════════════════════════════════════════════════════════════════\n\n");
    
    // Calculate overall statistics
    double total_throughput = 0;
    size_t count = 0;
    double max_throughput = 0;
    double min_throughput = 1e9;
    const char* max_name = "";
    const char* min_name = "";
    
    for (size_t i = 0; i < vj_benchmark_count(bench); i++) {
        const VJBenchResult* r = vj_benchmark_get_result(bench, i);
        if (r && r->throughput_mbps > 0) {
            total_throughput += r->throughput_mbps;
            count++;
            if (r->throughput_mbps > max_throughput) {
                max_throughput = r->throughput_mbps;
                max_name = r->name;
            }
            if (r->throughput_mbps < min_throughput) {
                min_throughput = r->throughput_mbps;
                min_name = r->name;
            }
        }
    }
    
    if (count > 0) {
        printf("  Average Throughput: %.2f MB/s\n", total_throughput / count);
        printf("  Best Performance:   %.2f MB/s (%s)\n", max_throughput, max_name);
        printf("  Worst Performance:  %.2f MB/s (%s)\n", min_throughput, min_name);
        
        // Calculate lines per second (estimate ~50 chars per line)
        double avg_throughput_bytes = (total_throughput / count) * 1024 * 1024;
        double lines_per_sec = avg_throughput_bytes / 50;
        printf("\n  Estimated Lines/sec: %.0f\n", lines_per_sec);
        
        // Check against architecture.md target
        printf("\n  Target (architecture.md): 10,000+ lines/second\n");
        if (lines_per_sec >= 10000) {
            printf("  Status: ✓ PASSED\n");
        } else {
            printf("  Status: ✗ BELOW TARGET\n");
        }
    }
    
    printf("\n═══════════════════════════════════════════════════════════════════════\n");
}

// ============================================================================
// Main
// ============================================================================

int main(int argc, char** argv) {
    // Parse arguments
    size_t iterations = 100;
    const char* format = "text";
    const char* output_file = nullptr;
    bool run_all = true;
    bool run_static = false;
    bool run_generated = false;
    bool run_scalability = false;
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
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
            printf("Lexer Benchmarks\n\n");
            printf("Usage: %s [OPTIONS]\n\n", argv[0]);
            printf("Options:\n");
            printf("  -i N          Number of iterations (default: 100)\n");
            printf("  -f FORMAT     Output format: text, json, csv, markdown\n");
            printf("  -o FILE       Output to file\n");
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
    VJBenchmark* bench = vj_benchmark_create("Lexer Performance Benchmarks");
    vj_benchmark_set_warmup(bench, 10);
    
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
    
    vj_benchmark_destroy(bench);
    return 0;
}
