/**
 * @file bench_cli.cpp
 * @brief Representative CLI-facing lexer/parser benchmark suite for Stage 9.
 *
 * This suite keeps one benchmark owner on the canonical `zig build bench` lane
 * for the front-end command surfaces that most closely mirror `vj lex` and the
 * source-loading phase of checkout `vj run` / `vj build`.
 */

#include "../tests/parser/llstar_test_helpers.h"
extern "C" {
#include "vj/benchmark.hpp"
#include "vj/arena.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef struct {
    char* source;
    size_t source_length;
} CliBenchCtx;

static bool g_quiet_mode = false;

static char* read_file_or_die(const char* path, size_t* length_out) {
    FILE* file = std::fopen(path, "rb");
    if (!file) {
        std::fprintf(stderr, "Failed to open benchmark input: %s\n", path);
        std::exit(1);
    }

    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fprintf(stderr, "Failed to seek benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    long file_size = std::ftell(file);
    if (file_size < 0) {
        std::fprintf(stderr, "Failed to read benchmark input size: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }
    if (std::fseek(file, 0, SEEK_SET) != 0) {
        std::fprintf(stderr, "Failed to rewind benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    char* buffer = static_cast<char*>(std::malloc(static_cast<size_t>(file_size) + 1));
    if (!buffer) {
        std::fprintf(stderr, "Failed to allocate benchmark input buffer for %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    size_t read_size = std::fread(buffer, 1, static_cast<size_t>(file_size), file);
    buffer[read_size] = '\0';
    std::fclose(file);

    if (length_out) {
        *length_out = read_size;
    }
    return buffer;
}

static void free_ctx(CliBenchCtx* ctx) {
    if (!ctx) {
        return;
    }
    std::free(ctx->source);
    ctx->source = nullptr;
    ctx->source_length = 0;
}

static void bench_lex(void* userdata) {
    CliBenchCtx* ctx = static_cast<CliBenchCtx*>(userdata);
    Lexer lexer;
    lexer_init(&lexer, ctx->source);

    while (!lexer_is_at_end(&lexer)) {
        Token token = lexer_next_token(&lexer);
        VJ_BENCH_KEEP(token.type);
    }
}

static void bench_parse(void* userdata) {
    CliBenchCtx* ctx = static_cast<CliBenchCtx*>(userdata);

    Arena arena;
    if (!arena_init(&arena, 64 * 1024)) {
        std::fprintf(stderr, "Failed to allocate parse arena for CLI benchmark\n");
        std::exit(1);
    }

    ASTProgram* program = test_parse_program_llstar(ctx->source, &arena);
    VJ_BENCH_KEEP(program);
    arena_destroy_contents(&arena);
}

static void run_suite(VJBenchmark* bench, size_t iterations,
                      const CliBenchCtx* hello_world_ctx,
                      const CliBenchCtx* module_import_ctx,
                      const CliBenchCtx* large_fixture_ctx) {
    if (!g_quiet_mode) {
        std::fprintf(stderr, "\n--- Representative CLI Benchmarks ---\n\n");
    }

    vj_benchmark_run_throughput(
        bench, "cli/lex_large_fixture", iterations, large_fixture_ctx->source_length, bench_lex,
        const_cast<CliBenchCtx*>(large_fixture_ctx));
    vj_benchmark_run_throughput(
        bench, "cli/parse_large_fixture", iterations, large_fixture_ctx->source_length, bench_parse,
        const_cast<CliBenchCtx*>(large_fixture_ctx));
    vj_benchmark_run_throughput(
        bench, "cli/parse_hello_world", iterations, hello_world_ctx->source_length, bench_parse,
        const_cast<CliBenchCtx*>(hello_world_ctx));
    vj_benchmark_run_throughput(
        bench, "cli/parse_basic_module_import", iterations, module_import_ctx->source_length,
        bench_parse, const_cast<CliBenchCtx*>(module_import_ctx));
}

static void print_usage(const char* program) {
    std::printf("Representative CLI Benchmarks\n\n");
    std::printf("Usage: %s [OPTIONS] <hello-world.vj> <module-import.vj> <large-fixture.vj>\n\n", program);
    std::printf("Options:\n");
    std::printf("  -i N          Number of iterations per benchmark (default: 5)\n");
    std::printf("  -f FORMAT     Output format: text, json, csv, markdown\n");
    std::printf("  -o FILE       Output to file\n");
    std::printf("  -q, --quiet   Suppress progress output\n");
    std::printf("  -h, --help    Show this help\n");
}

int main(int argc, char** argv) {
    size_t iterations = 5;
    const char* format = "text";
    const char* output_file = nullptr;
    const char* positional[3] = { nullptr, nullptr, nullptr };
    int positional_count = 0;

    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = static_cast<size_t>(std::atol(argv[++i]));
        } else if (std::strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        } else if (std::strcmp(argv[i], "-q") == 0 || std::strcmp(argv[i], "--quiet") == 0) {
            g_quiet_mode = true;
        } else if (std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (positional_count < 3) {
            positional[positional_count++] = argv[i];
        } else {
            std::fprintf(stderr, "Unexpected argument: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (positional_count != 3) {
        std::fprintf(stderr,
                     "Expected benchmark inputs for hello-world, module-import, and large fixture.\n");
        print_usage(argv[0]);
        return 1;
    }

    if (std::strcmp(format, "json") == 0 || output_file != nullptr) {
        g_quiet_mode = true;
    }

    CliBenchCtx hello_world_ctx = {};
    CliBenchCtx module_import_ctx = {};
    CliBenchCtx large_fixture_ctx = {};

    hello_world_ctx.source = read_file_or_die(positional[0], &hello_world_ctx.source_length);
    module_import_ctx.source = read_file_or_die(positional[1], &module_import_ctx.source_length);
    large_fixture_ctx.source = read_file_or_die(positional[2], &large_fixture_ctx.source_length);

    VJBenchmark* bench = vj_benchmark_create("Representative CLI Benchmark Suite");
    if (!bench) {
        std::fprintf(stderr, "Failed to create CLI benchmark suite\n");
        free_ctx(&hello_world_ctx);
        free_ctx(&module_import_ctx);
        free_ctx(&large_fixture_ctx);
        return 1;
    }
    vj_benchmark_set_warmup(bench, 2);

    run_suite(bench, iterations, &hello_world_ctx, &module_import_ctx, &large_fixture_ctx);

    VJBenchFormat fmt = VJ_BENCH_FORMAT_TEXT;
    if (std::strcmp(format, "json") == 0) {
        fmt = VJ_BENCH_FORMAT_JSON;
    } else if (std::strcmp(format, "csv") == 0) {
        fmt = VJ_BENCH_FORMAT_CSV;
    } else if (std::strcmp(format, "markdown") == 0) {
        fmt = VJ_BENCH_FORMAT_MARKDOWN;
    }

    if (output_file) {
        vj_benchmark_save(bench, output_file, fmt);
        std::printf("Results saved to: %s\n", output_file);
    } else {
        vj_benchmark_report(bench, stdout, fmt);
    }

    vj_benchmark_destroy(bench);
    free_ctx(&hello_world_ctx);
    free_ctx(&module_import_ctx);
    free_ctx(&large_fixture_ctx);
    return 0;
}
