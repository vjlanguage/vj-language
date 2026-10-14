/**
 * @file bench_json.cpp
 * @brief Representative JSON-heavy stdlib benchmark suite for Stage 9.
 *
 * This suite keeps one benchmark owner on the canonical `zig build bench`
 * graph for compile-and-run flows that heavily exercise `std/json` on the
 * VJ Language C++ source layer.
 */

#include "../tests/parser/llstar_test_helpers.h"
extern "C" {
#include "vj/arena.hpp"
#include "vj/benchmark.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir.hpp"
#include "vj/ir_builder.hpp"
#include "vj/module.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/vm.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>

typedef struct {
    const char* entry_path;
    char* source;
} JsonBenchCtx;

static bool g_quiet_mode = false;

static char* read_file_or_die(const char* path) {
    FILE* file = std::fopen(path, "rb");
    if (!file) {
        std::fprintf(stderr, "Failed to open JSON benchmark input: %s\n", path);
        std::exit(1);
    }

    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fprintf(stderr, "Failed to seek JSON benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    long file_size = std::ftell(file);
    if (file_size < 0) {
        std::fprintf(stderr, "Failed to read JSON benchmark input size: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }
    if (std::fseek(file, 0, SEEK_SET) != 0) {
        std::fprintf(stderr, "Failed to rewind JSON benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    char* buffer = static_cast<char*>(std::malloc(static_cast<size_t>(file_size) + 1));
    if (!buffer) {
        std::fprintf(stderr, "Failed to allocate JSON benchmark input buffer for %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    size_t read_size = std::fread(buffer, 1, static_cast<size_t>(file_size), file);
    buffer[read_size] = '\0';
    std::fclose(file);
    return buffer;
}

static void free_ctx(JsonBenchCtx* ctx) {
    if (!ctx) {
        return;
    }
    std::free(ctx->source);
    ctx->source = nullptr;
}

static void fail_pipeline(const char* stage, const char* path, const char* message) {
    std::fprintf(stderr, "JSON benchmark %s failed for %s: %s\n", stage, path,
                 message ? message : "unknown error");
    std::exit(1);
}

static void bench_json_pipeline(void* userdata) {
    JsonBenchCtx* ctx = static_cast<JsonBenchCtx*>(userdata);

    Arena* arena = arena_create(16 * 1024 * 1024);
    if (!arena) {
        fail_pipeline("arena_create", ctx->entry_path, "out of memory");
    }

    TypeContext* type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (!type_ctx || !type_context_init(type_ctx, arena)) {
        arena_destroy(arena);
        fail_pipeline("type_context_init", ctx->entry_path, "failed to initialize type context");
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

    VJModuleLoader* loader = static_cast<VJModuleLoader*>(analyzer->module_loader);
    if (!loader) {
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("module_loader_create", ctx->entry_path, "failed to create module loader");
    }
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

    IRModule* ir_module = ir_builder_get_module(builder);
    BCModule* bc_module = bc_emit_module(ir_module);
    if (!bc_module) {
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("bc_emit_module", ctx->entry_path, "failed to emit bytecode");
    }

    VjVM* vm = vj_vm_create();
    if (!vm) {
        bc_module_destroy(bc_module);
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("vj_vm_create", ctx->entry_path, "failed to create VM");
    }

    if (vj_vm_load_module(vm, bc_module) != VJ_RESULT_OK) {
        vj_vm_destroy(vm);
        bc_module_destroy(bc_module);
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("vj_vm_load_module", ctx->entry_path, "failed to load bytecode");
    }

    VjResult run_result = vj_vm_run(vm);
    if (!(run_result == VJ_RESULT_OK || run_result == VJ_RESULT_HALTED)) {
        vj_vm_destroy(vm);
        bc_module_destroy(bc_module);
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("vj_vm_run", ctx->entry_path, "runtime error");
    }

    VJ_BENCH_KEEP(vm->instructions_executed);

    vj_vm_destroy(vm);
    bc_module_destroy(bc_module);
    ir_module_destroy(ir_module);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

static void run_suite(VJBenchmark* bench, size_t iterations,
                      const JsonBenchCtx* native_values_ctx,
                      const JsonBenchCtx* sibling_exports_ctx,
                      const JsonBenchCtx* binary_safety_ctx) {
    if (!g_quiet_mode) {
        std::fprintf(stderr, "\n--- Representative JSON-Heavy Stdlib Benchmarks ---\n\n");
    }

    vj_benchmark_run(bench, "json/run_native_values_regression", iterations, bench_json_pipeline,
                     const_cast<JsonBenchCtx*>(native_values_ctx));
    vj_benchmark_run(bench, "json/run_sibling_exports_regression", iterations,
                     bench_json_pipeline, const_cast<JsonBenchCtx*>(sibling_exports_ctx));
    vj_benchmark_run(bench, "json/run_binary_safety_regression", iterations, bench_json_pipeline,
                     const_cast<JsonBenchCtx*>(binary_safety_ctx));
}

static void print_usage(const char* program) {
    std::printf("Representative JSON-Heavy Stdlib Benchmarks\n\n");
    std::printf("Usage: %s [OPTIONS] <native-values.vj> <sibling-exports.vj> <binary-safety.vj>\n\n",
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
                     "Expected benchmark inputs for native-values, sibling-exports, and "
                     "binary-safety JSON flows.\n");
        print_usage(argv[0]);
        return 1;
    }

    if (std::strcmp(format, "json") == 0 || output_file != nullptr) {
        g_quiet_mode = true;
    }

    JsonBenchCtx native_values_ctx = { positional[0], read_file_or_die(positional[0]) };
    JsonBenchCtx sibling_exports_ctx = { positional[1], read_file_or_die(positional[1]) };
    JsonBenchCtx binary_safety_ctx = { positional[2], read_file_or_die(positional[2]) };

    VJBenchmark* bench = vj_benchmark_create("Representative JSON-Heavy Stdlib Benchmark Suite");
    if (!bench) {
        std::fprintf(stderr, "Failed to create JSON benchmark suite\n");
        free_ctx(&native_values_ctx);
        free_ctx(&sibling_exports_ctx);
        free_ctx(&binary_safety_ctx);
        return 1;
    }
    vj_benchmark_set_warmup(bench, 1);

    run_suite(bench, iterations, &native_values_ctx, &sibling_exports_ctx, &binary_safety_ctx);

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
    free_ctx(&native_values_ctx);
    free_ctx(&sibling_exports_ctx);
    free_ctx(&binary_safety_ctx);
    return 0;
}
