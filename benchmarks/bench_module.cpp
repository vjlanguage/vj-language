/**
 * @file bench_module.cpp
 * @brief Representative module-heavy benchmark suite for Stage 9.
 *
 * This suite keeps one benchmark owner on the canonical `zig build bench`
 * graph for module-heavy parse/semantic/IR work that mirrors the current
 * loader-owned import and module-ordering surfaces in the VJ Language C++
 * source layer.
 */

#include "../tests/parser/llstar_test_helpers.h"
extern "C" {
#include "vj/arena.hpp"
#include "vj/benchmark.hpp"
#include "vj/ir.hpp"
#include "vj/ir_builder.hpp"
#include "vj/module.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef struct {
    const char* entry_path;
    char* source;
    size_t source_length;
} ModuleBenchCtx;

static bool g_quiet_mode = false;

static char* read_file_or_die(const char* path, size_t* length_out) {
    FILE* file = std::fopen(path, "rb");
    if (!file) {
        std::fprintf(stderr, "Failed to open module benchmark input: %s\n", path);
        std::exit(1);
    }

    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fprintf(stderr, "Failed to seek module benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    long file_size = std::ftell(file);
    if (file_size < 0) {
        std::fprintf(stderr, "Failed to read module benchmark input size: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }
    if (std::fseek(file, 0, SEEK_SET) != 0) {
        std::fprintf(stderr, "Failed to rewind module benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    char* buffer = static_cast<char*>(std::malloc(static_cast<size_t>(file_size) + 1));
    if (!buffer) {
        std::fprintf(stderr, "Failed to allocate module benchmark input buffer for %s\n", path);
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

static void free_ctx(ModuleBenchCtx* ctx) {
    if (!ctx) {
        return;
    }
    std::free(ctx->source);
    ctx->source = nullptr;
    ctx->source_length = 0;
}

static size_t count_module_instructions(const IRModule* module) {
    size_t count = 0;
    for (const IRFunction* func = module->first_function; func; func = func->next) {
        for (const IRBasicBlock* block = func->first_block; block; block = block->next) {
            for (const IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
                count++;
            }
        }
    }
    return count;
}

static void fail_pipeline(const char* stage, const char* path, const char* message) {
    std::fprintf(stderr, "Module benchmark %s failed for %s: %s\n", stage, path,
                 message ? message : "unknown error");
    std::exit(1);
}

static void bench_module_pipeline(void* userdata) {
    ModuleBenchCtx* ctx = static_cast<ModuleBenchCtx*>(userdata);

    Arena* arena = arena_create(16 * 1024 * 1024);
    if (!arena) {
        fail_pipeline("arena_create", ctx->entry_path, "out of memory");
    }

    TypeContext* type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (!type_ctx || !type_context_init(type_ctx, arena)) {
        arena_destroy(arena);
        fail_pipeline("type_context_init", ctx->entry_path, "failed to initialize type context");
    }

    VJModuleResolverConfig resolver_config = {};
    resolver_config.allow_relative = true;
    resolver_config.allow_absolute = true;

    VJModuleLoader* loader = module_loader_create(arena, &resolver_config);
    if (!loader) {
        arena_destroy(arena);
        fail_pipeline("module_loader_create", ctx->entry_path, "failed to create module loader");
    }

    bool parse_failed = false;
    ASTProgram* program = test_parse_program_llstar(ctx->source, arena, &parse_failed);
    parse_failed = parse_failed || !program;
    if (parse_failed) {
        arena_destroy(arena);
        fail_pipeline("parser_parse", ctx->entry_path, "parse error");
    }

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_ctx, arena);
    if (!analyzer) {
        arena_destroy(arena);
        fail_pipeline("semantic_analyzer_create", ctx->entry_path,
                      "failed to create semantic analyzer");
    }

    analyzer->module_loader = loader;
    analyzer->source_path = ctx->entry_path;
    if (!semantic_register_builtins(analyzer)) {
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("semantic_register_builtins", ctx->entry_path,
                      "failed to register builtins");
    }

    if (!semantic_analyze(analyzer, program) || analyzer->has_errors) {
        const SemanticError* first_error = semantic_first_error(analyzer);
        const char* message =
            (first_error && first_error->message && first_error->message[0] != '\0')
                ? first_error->message
                : "semantic error";
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("semantic_analyze", ctx->entry_path, message);
    }

    if (!module_loader_register_cli_module(loader, ctx->entry_path, program,
                                           analyzer->symbol_table, analyzer)) {
        const char* message = module_loader_get_error(loader);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("module_loader_register_cli_module", ctx->entry_path, message);
    }

    IRBuilder* builder = ir_builder_create(ctx->entry_path);
    if (!builder) {
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("ir_builder_create", ctx->entry_path, "failed to create IR builder");
    }

    if (!ir_builder_build_program(builder, program, analyzer->symbol_table, loader) ||
        ir_builder_has_error(builder)) {
        const char* message = ir_builder_get_error(builder);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("ir_builder_build_program", ctx->entry_path, message);
    }

    IRModule* module = ir_builder_get_module(builder);
    size_t instruction_count = count_module_instructions(module);
    VJ_BENCH_KEEP(instruction_count);

    ir_module_destroy(module);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

static void run_suite(VJBenchmark* bench, size_t iterations, const ModuleBenchCtx* two_hop_ctx,
                      const ModuleBenchCtx* three_hop_ctx, const ModuleBenchCtx* diamond_ctx,
                      const ModuleBenchCtx* entry_phase_ctx,
                      const ModuleBenchCtx* callback_ref_ctx) {
    if (!g_quiet_mode) {
        std::fprintf(stderr, "\n--- Representative Module-Heavy Benchmarks ---\n\n");
    }

    vj_benchmark_run(bench, "modules/compile_two_hop_import", iterations, bench_module_pipeline,
                     const_cast<ModuleBenchCtx*>(two_hop_ctx));
    vj_benchmark_run(bench, "modules/compile_three_hop_import", iterations, bench_module_pipeline,
                     const_cast<ModuleBenchCtx*>(three_hop_ctx));
    vj_benchmark_run(bench, "modules/compile_diamond_import", iterations, bench_module_pipeline,
                     const_cast<ModuleBenchCtx*>(diamond_ctx));
    vj_benchmark_run(bench, "modules/compile_entry_phase_import", iterations,
                     bench_module_pipeline, const_cast<ModuleBenchCtx*>(entry_phase_ctx));
    vj_benchmark_run(bench, "modules/compile_callback_ref_import", iterations,
                     bench_module_pipeline, const_cast<ModuleBenchCtx*>(callback_ref_ctx));
}

static void print_usage(const char* program) {
    std::printf("Representative Module-Heavy Benchmarks\n\n");
    std::printf(
        "Usage: %s [OPTIONS] <two-hop.vj> <three-hop.vj> <diamond.vj> <entry-phase.vj> "
        "<callback-ref.vj>\n\n",
        program);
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
    const char* positional[5] = { nullptr, nullptr, nullptr, nullptr, nullptr };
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
        } else if (positional_count < 5) {
            positional[positional_count++] = argv[i];
        } else {
            std::fprintf(stderr, "Unexpected argument: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    if (positional_count != 5) {
        std::fprintf(stderr,
                     "Expected benchmark inputs for two-hop, three-hop, diamond, entry-phase, "
                     "and callback-ref module graphs.\n");
        print_usage(argv[0]);
        return 1;
    }

    if (std::strcmp(format, "json") == 0 || output_file != nullptr) {
        g_quiet_mode = true;
    }

    ModuleBenchCtx two_hop_ctx = {};
    ModuleBenchCtx three_hop_ctx = {};
    ModuleBenchCtx diamond_ctx = {};
    ModuleBenchCtx entry_phase_ctx = {};
    ModuleBenchCtx callback_ref_ctx = {};

    two_hop_ctx.entry_path = positional[0];
    two_hop_ctx.source = read_file_or_die(positional[0], &two_hop_ctx.source_length);
    three_hop_ctx.entry_path = positional[1];
    three_hop_ctx.source = read_file_or_die(positional[1], &three_hop_ctx.source_length);
    diamond_ctx.entry_path = positional[2];
    diamond_ctx.source = read_file_or_die(positional[2], &diamond_ctx.source_length);
    entry_phase_ctx.entry_path = positional[3];
    entry_phase_ctx.source = read_file_or_die(positional[3], &entry_phase_ctx.source_length);
    callback_ref_ctx.entry_path = positional[4];
    callback_ref_ctx.source = read_file_or_die(positional[4], &callback_ref_ctx.source_length);

    VJBenchmark* bench = vj_benchmark_create("Representative Module-Heavy Benchmark Suite");
    if (!bench) {
        std::fprintf(stderr, "Failed to create module-heavy benchmark suite\n");
        free_ctx(&two_hop_ctx);
        free_ctx(&three_hop_ctx);
        free_ctx(&diamond_ctx);
        free_ctx(&entry_phase_ctx);
        free_ctx(&callback_ref_ctx);
        return 1;
    }
    vj_benchmark_set_warmup(bench, 2);

    run_suite(bench, iterations, &two_hop_ctx, &three_hop_ctx, &diamond_ctx,
              &entry_phase_ctx, &callback_ref_ctx);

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
    free_ctx(&two_hop_ctx);
    free_ctx(&three_hop_ctx);
    free_ctx(&diamond_ctx);
    free_ctx(&entry_phase_ctx);
    free_ctx(&callback_ref_ctx);
    return 0;
}
