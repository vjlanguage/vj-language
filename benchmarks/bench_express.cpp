/**
 * @file bench_express.cpp
 * @brief Representative Express/web benchmark suite for Stage 9.
 *
 * This suite keeps one benchmark owner on the canonical `zig build bench`
 * graph for compile-and-run Express/web scenarios while public Express/web
 * performance claims remain on the internal-only lane until separately
 * promoted with archived release evidence.
 */

#include "vj/arena.hpp"
#include "vj/benchmark.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir.hpp"
#include "vj/ir_builder.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/module.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/types.hpp"
#include "vj/vm.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

typedef struct {
    const char* entry_path;
    char* source;
} ExpressBenchCtx;

static bool g_quiet_mode = false;

static VJBenchFormat parse_format(const char* format) {
    if (std::strcmp(format, "json") == 0) {
        return VJ_BENCH_FORMAT_JSON;
    }
    if (std::strcmp(format, "csv") == 0) {
        return VJ_BENCH_FORMAT_CSV;
    }
    if (std::strcmp(format, "markdown") == 0) {
        return VJ_BENCH_FORMAT_MARKDOWN;
    }
    return VJ_BENCH_FORMAT_TEXT;
}

static char* read_file_or_die(const char* path) {
    FILE* file = std::fopen(path, "rb");
    if (!file) {
        std::fprintf(stderr, "Failed to open Express benchmark input: %s\n", path);
        std::exit(1);
    }

    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fprintf(stderr, "Failed to seek Express benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    long file_size = std::ftell(file);
    if (file_size < 0) {
        std::fprintf(stderr, "Failed to read Express benchmark input size: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }
    if (std::fseek(file, 0, SEEK_SET) != 0) {
        std::fprintf(stderr, "Failed to rewind Express benchmark input: %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    char* buffer = static_cast<char*>(std::malloc(static_cast<size_t>(file_size) + 1));
    if (!buffer) {
        std::fprintf(stderr, "Failed to allocate Express benchmark input buffer for %s\n", path);
        std::fclose(file);
        std::exit(1);
    }

    size_t read_size = std::fread(buffer, 1, static_cast<size_t>(file_size), file);
    buffer[read_size] = '\0';
    std::fclose(file);
    return buffer;
}

static void free_ctx(ExpressBenchCtx* ctx) {
    if (!ctx) {
        return;
    }
    std::free(ctx->source);
    ctx->source = nullptr;
}

static std::string stable_message(const char* message) {
    return message ? std::string(message) : std::string("unknown error");
}

static void fail_pipeline(const char* stage, const char* path, const char* message) {
    std::fprintf(stderr, "Express benchmark %s failed for %s: %s\n", stage, path,
                 message ? message : "unknown error");
    std::exit(1);
}

static void bench_express_pipeline(void* userdata) {
    ExpressBenchCtx* ctx = static_cast<ExpressBenchCtx*>(userdata);

    Arena* arena = arena_create(16 * 1024 * 1024);
    if (!arena) {
        fail_pipeline("arena_create", ctx->entry_path, "out of memory");
    }

    TypeContext* type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (!type_ctx || !type_context_init(type_ctx, arena)) {
        arena_destroy(arena);
        fail_pipeline("type_context_init", ctx->entry_path, "failed to initialize type context");
    }

    LLStarParser* parser = llstar_parser_create(ctx->source, arena);
    if (!parser) {
        arena_destroy(arena);
        fail_pipeline("llstar_parser_create", ctx->entry_path, "failed to create parser");
    }

    ASTProgram* program = (ASTProgram*)llstar_parse_program(parser);
    const bool parse_failed = llstar_has_errors(parser) || !program;
    llstar_parser_destroy(parser);
    if (parse_failed) {
        arena_destroy(arena);
        fail_pipeline("llstar_parse_program", ctx->entry_path, "parse error");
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
        const char* raw_message =
            (first_error && first_error->message && first_error->message[0] != '\0')
                ? first_error->message
                : "semantic error";
        const std::string message = stable_message(raw_message) +
                                    " (" +
                                    (first_error && first_error->file_path
                                         ? first_error->file_path
                                         : ctx->entry_path) +
                                    ":" +
                                    std::to_string(first_error ? first_error->line : 0) +
                                    ":" +
                                    std::to_string(first_error ? first_error->column : 0) +
                                    ")";
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("semantic_analyze", ctx->entry_path, message.c_str());
    }

    if (!module_loader_register_cli_module(loader, ctx->entry_path, program,
                                           analyzer->symbol_table, analyzer)) {
        const std::string message = stable_message(module_loader_get_error(loader));
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("module_loader_register_cli_module", ctx->entry_path, message.c_str());
    }

    IRBuilder* builder = ir_builder_create(ctx->entry_path);
    if (!builder) {
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("ir_builder_create", ctx->entry_path, "failed to create IR builder");
    }

    if (!ir_builder_build_program(builder, program, analyzer->symbol_table, loader) ||
        ir_builder_has_error(builder)) {
        const std::string message = stable_message(ir_builder_get_error(builder));
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("ir_builder_build_program", ctx->entry_path, message.c_str());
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

    if (!vj_vm_register_stdlib(vm)) {
        vj_vm_destroy(vm);
        bc_module_destroy(bc_module);
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("vj_vm_register_stdlib", ctx->entry_path,
                      "failed to register standard library");
    }

    if (vj_vm_load_module(vm, bc_module) != VJ_RESULT_OK) {
        const std::string vm_error = stable_message(vj_vm_get_error_message(vm));
        vj_vm_destroy(vm);
        bc_module_destroy(bc_module);
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        fail_pipeline("vj_vm_load_module", ctx->entry_path, vm_error.c_str());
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
    vj_types_shutdown();
}

static void run_suite(VJBenchmark* bench, size_t iterations,
                      const ExpressBenchCtx* router_profile_ctx,
                      const ExpressBenchCtx* small_prod_app_ctx,
                      const ExpressBenchCtx* nested_error_ctx) {
    if (!g_quiet_mode) {
        std::fprintf(stderr, "\n--- Representative Express/Web Benchmarks ---\n\n");
    }

    // Keep profile-heavy router follow-up on the current perf-lab watchpoint
    // lane until a
    // later owner promotes it through the same change that updates the release
    // owner docs, contributor guidance, and focused checker evidence together.
    // `express/run_router_profile_matrix` stays non-blocking on the
    // canonical Express comparison owner while only
    // `express/run_small_prod_app_cycle` and
    // `express/run_nested_router_error_cycle` remain RC/GA-blocking candidate
    // evidence there until a later owner promotes the profile-heavy lane.
    vj_benchmark_run(bench, "express/run_router_profile_matrix", iterations,
                     bench_express_pipeline, const_cast<ExpressBenchCtx*>(router_profile_ctx));
    if (!small_prod_app_ctx || !small_prod_app_ctx->entry_path) {
        return;
    }
    // Keep app/router composition plus handler/params coverage on the current
    // RC/GA candidate lane through the owned small production-style app
    // workload, rather than through a secondary Express fixture or helper-only
    // proof path.
    vj_benchmark_run(bench, "express/run_small_prod_app_cycle", iterations,
                     bench_express_pipeline, const_cast<ExpressBenchCtx*>(small_prod_app_ctx));
    if (!nested_error_ctx || !nested_error_ctx->entry_path) {
        return;
    }
    // Keep nested-routing plus error-path coverage on that same canonical
    // RC/GA comparison lane through the owned nested-router error workload,
    // rather than through helper-only router fixtures or secondary error
    // middleware proofs.
    vj_benchmark_run(bench, "express/run_nested_router_error_cycle", iterations,
                     bench_express_pipeline, const_cast<ExpressBenchCtx*>(nested_error_ctx));
}

static void print_usage(const char* program) {
    std::printf("Representative Express/Web Benchmarks\n\n");
    std::printf(
        "Usage: %s [OPTIONS] <router-profile.vj> "
        "[<small-prod-app.vj> <nested-error.vj>]\n\n",
        program);
    std::printf("Options:\n");
    std::printf("  -i N          Number of iterations per benchmark (default: 5)\n");
    std::printf("  -f FORMAT     Output format: text, json, csv, markdown\n");
    std::printf("  -o FILE       Output to file\n");
    std::printf("  --baseline FILE  Baseline JSON file for comparison\n");
    std::printf("  --threshold PCT  Regression threshold percentage (default: 5)\n");
    std::printf("  --fail-on-regression Exit non-zero if a regression is detected\n");
    std::printf("  -q, --quiet   Suppress progress output\n");
    std::printf("  -h, --help    Show this help\n");
}

int main(int argc, char** argv) {
    size_t iterations = 5;
    const char* format = "text";
    const char* output_file = nullptr;
    const char* baseline_file = nullptr;
    double regression_threshold = 5.0;
    bool fail_on_regression = false;
    const char* positional[3] = { nullptr, nullptr, nullptr };
    int positional_count = 0;

    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            iterations = static_cast<size_t>(std::atol(argv[++i]));
        } else if (std::strcmp(argv[i], "-f") == 0 && i + 1 < argc) {
            format = argv[++i];
        } else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            output_file = argv[++i];
        } else if (std::strcmp(argv[i], "--baseline") == 0 && i + 1 < argc) {
            baseline_file = argv[++i];
        } else if (std::strcmp(argv[i], "--threshold") == 0 && i + 1 < argc) {
            regression_threshold = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "--fail-on-regression") == 0) {
            fail_on_regression = true;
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

    if (positional_count != 1 && positional_count != 3) {
        std::fprintf(stderr,
                     "Expected benchmark inputs for router-profile only or for the full "
                     "router-profile, small-prod-app, and nested-error suite.\n");
        print_usage(argv[0]);
        return 1;
    }

    if (std::strcmp(format, "json") == 0 || output_file != nullptr) {
        g_quiet_mode = true;
    }

    ExpressBenchCtx router_profile_ctx = {};
    ExpressBenchCtx small_prod_app_ctx = {};
    ExpressBenchCtx nested_error_ctx = {};

    router_profile_ctx.entry_path = positional[0];
    router_profile_ctx.source = read_file_or_die(positional[0]);
    if (positional_count == 3) {
        small_prod_app_ctx.entry_path = positional[1];
        small_prod_app_ctx.source = read_file_or_die(positional[1]);
        nested_error_ctx.entry_path = positional[2];
        nested_error_ctx.source = read_file_or_die(positional[2]);
    }

    VJBenchmark* bench = vj_benchmark_create("Representative Express/Web Benchmark Suite");
    if (!bench) {
        std::fprintf(stderr, "Failed to create Express benchmark suite\n");
        free_ctx(&router_profile_ctx);
        free_ctx(&small_prod_app_ctx);
        free_ctx(&nested_error_ctx);
        return 1;
    }
    vj_benchmark_set_warmup(bench, 2);
    vj_benchmark_set_iterations(bench, iterations);
    vj_benchmark_set_threshold(bench, regression_threshold);
    if (baseline_file && !vj_benchmark_load_baseline(bench, baseline_file)) {
        std::fprintf(stderr, "failed to load baseline: %s\n", baseline_file);
        vj_benchmark_destroy(bench);
        free_ctx(&router_profile_ctx);
        free_ctx(&small_prod_app_ctx);
        free_ctx(&nested_error_ctx);
        return 1;
    }

    run_suite(bench, iterations, &router_profile_ctx, &small_prod_app_ctx, &nested_error_ctx);

    VJBenchFormat fmt = parse_format(format);

    if (output_file) {
        if (!vj_benchmark_save(bench, output_file, fmt)) {
            std::fprintf(stderr, "failed to save benchmark output: %s\n", output_file);
            vj_benchmark_destroy(bench);
            free_ctx(&router_profile_ctx);
            free_ctx(&small_prod_app_ctx);
            free_ctx(&nested_error_ctx);
            return 1;
        }
    } else {
        vj_benchmark_report(bench, stdout, fmt);
    }

    const bool has_regression = baseline_file && vj_benchmark_has_regression(bench);

    vj_benchmark_destroy(bench);
    free_ctx(&router_profile_ctx);
    free_ctx(&small_prod_app_ctx);
    free_ctx(&nested_error_ctx);
    if (has_regression && fail_on_regression) {
        return 1;
    }
    return 0;
}
