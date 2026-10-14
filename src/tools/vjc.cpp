/**
 * @file vjc.cpp
 * @brief VJ Standalone Compiler - Compile VJ source to bytecode
 * @author VJ Language Team
 * @version 1.0.0
 * @date 2026-02-05
 * 
 * Stage 9 ownership warning: this is a dedicated auxiliary tool entrypoint,
 * not the canonical shipped release-line CLI. For `vj` or `release-*`
 * behavior, check the VJ Language C++ source-layer root cause in src/main.cpp first;
 * only edit this file when the standalone compiler tool contract itself is
 * the broken surface.
 * Edit-frozen for shipped `vj` / `release-*` behavior: do not patch release-line
 * CLI behavior here unless the standalone tool contract itself is the broken
 * surface.
 * 
 * Command-line interface for the VJ compiler.
 * Compiles VJ source files to bytecode, IR, or native code.
 * 
 * Usage:
 *   vjc source.vj                        Compile to bytecode
 *   vjc -o output.vjbc source.vj         Specify output file
 *   vjc -O2 source.vj                    Optimization level
 *   vjc --emit-ir source.vj              Emit diagnostic IR listing
 *   vjc --emit-asm source.vj             Emit assembly
 *   vjc --emit-llvm source.vj            Emit LLVM IR
 *   vjc --target x86_64-linux source.vj  Cross-compile
 *   vjc -c source.vj                     Compile only (no link)
 *   vjc --check source.vj                Type check only
 */

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <cctype>
#include <getopt.h>
#include "vj/ast.hpp"
#include "vj/version.hpp"
#include "vj/preprocessor.hpp"
#include "vj/ir_serial.hpp"
#include "vj/bytecode.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/arena.hpp"
#include "vj/ir_builder.hpp"
#include "vj/linker.hpp"          // For bytecode linking
#include "vj/native_codegen.hpp"  // For LLVM backend native code generation
#include "vj/optimizer.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/parser/parser_session.hpp"


// ============================================================================
// Emit Modes
// ============================================================================

enum class EmitMode : uint8_t {
    EMIT_BYTECODE,      // Default: emit .vjbc bytecode
    EMIT_IR,            // Emit diagnostic intermediate-representation listing
    EMIT_ASM,           // Emit assembly (via native backend)
    EMIT_LLVM,          // Emit LLVM IR
    EMIT_OBJ,           // Emit object file
};

using enum EmitMode;

// ============================================================================
// Optimization Levels
// ============================================================================

enum class OptLevel : uint8_t {
    OPT_LEVEL_0 = 0,    // No optimization
    OPT_LEVEL_1 = 1,    // Basic optimization
    OPT_LEVEL_2 = 2,    // Standard optimization (default)
    OPT_LEVEL_3 = 3,    // Aggressive optimization
    OPT_LEVEL_S = 4,    // Optimize for size
};

using enum OptLevel;

// ============================================================================
// Compiler Options
// ============================================================================

struct CompilerOptions {
    const char** input_files;       // Source/bytecode files (array)
    size_t input_file_count;        // Number of input files
    const char* output_file;        // Output file (nullptr = auto-generate)
    EmitMode emit_mode;             // What to emit
    OptLevel opt_level;             // Optimization level
    const char* target_triple;      // Target platform (nullptr = host)
    bool compile_only;              // -c flag: compile, don't link
    bool check_only;                // --check: type check only
    bool link_mode;                 // --link: link bytecode files
    bool verbose;                   // Verbose output
    bool show_stats;                // Show compilation statistics
    bool debug_info;                // Include debug information
    bool warnings_as_errors;        // Treat warnings as errors
};

// ============================================================================
// Utility Functions
// ============================================================================

static NativePlatform parse_target_triple(const char* target_triple) {
    if (target_triple == nullptr || target_triple[0] == '\0' ||
        strcmp(target_triple, "host") == 0) {
        return NATIVE_PLATFORM_HOST;
    }
    if (strcmp(target_triple, "x86_64-linux") == 0 ||
        strcmp(target_triple, "x86_64-linux-gnu") == 0 ||
        strcmp(target_triple, "x86_64-unknown-linux-gnu") == 0) {
        return NATIVE_PLATFORM_LINUX_X64;
    }
    if (strcmp(target_triple, "aarch64-linux") == 0 ||
        strcmp(target_triple, "aarch64-linux-gnu") == 0 ||
        strcmp(target_triple, "aarch64-unknown-linux-gnu") == 0) {
        return NATIVE_PLATFORM_LINUX_ARM64;
    }
    if (strcmp(target_triple, "x86_64-macos") == 0 ||
        strcmp(target_triple, "x86_64-apple-darwin") == 0) {
        return NATIVE_PLATFORM_MACOS_X64;
    }
    if (strcmp(target_triple, "aarch64-macos") == 0 ||
        strcmp(target_triple, "aarch64-apple-darwin") == 0 ||
        strcmp(target_triple, "arm64-apple-darwin") == 0) {
        return NATIVE_PLATFORM_MACOS_ARM64;
    }
    if (strcmp(target_triple, "x86_64-windows") == 0 ||
        strcmp(target_triple, "x86_64-pc-windows-msvc") == 0) {
        return NATIVE_PLATFORM_WINDOWS_X64;
    }
    if (strcmp(target_triple, "wasm32") == 0 ||
        strcmp(target_triple, "wasm32-unknown-unknown") == 0) {
        return NATIVE_PLATFORM_WASM;
    }
    fprintf(stderr, "Warning: Unknown target '%s'; using host platform\n", target_triple);
    return NATIVE_PLATFORM_HOST;
}

/**
 * Parse target triple to platform enum.
 * Supported formats:
 *   x86_64-linux, x86_64-linux-gnu, x86_64-unknown-linux-gnu
 *   aarch64-linux, aarch64-linux-gnu, aarch64-unknown-linux-gnu
 *   x86_64-macos, x86_64-apple-darwin
 *   aarch64-macos, aarch64-apple-darwin, arm64-apple-darwin
 *   x86_64-windows, x86_64-pc-windows-msvc
 *   wasm32, wasm32-unknown-unknown
 */

static char* read_file(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        fprintf(stderr, "Error: Could not open file '%s'\n", filename);
        return nullptr;
    }

    fseek(file, 0, SEEK_END);
    long const file_size = ftell(file);
    if (file_size < 0) {
        fclose(file);
        return nullptr;
    }
    size_t const size = static_cast<size_t>(file_size);
    fseek(file, 0, SEEK_SET);

    char* buffer = (char*)vj_heap_alloc(size + 1);
    if (!buffer) {
        fprintf(stderr, "Error: Could not allocate memory for file\n");
        fclose(file);
        return nullptr;
    }

    size_t const chunks_read = fread(buffer, size, 1, file);
    if (chunks_read != 1 && size != 0) {
        vj_heap_free(buffer);
        fclose(file);
        return nullptr;
    }
    buffer[size] = '\0';
    
    fclose(file);
    return buffer;
}

static const char* generate_output_filename(const char* input_file, EmitMode mode) {
    static char output[512];
    const char* base = input_file;
    const char* dot = strrchr(input_file, '.');
    size_t base_len = dot ? (size_t)(dot - input_file) : strlen(input_file);
    
    // Copy base name
    base_len = std::min(base_len, sizeof(output) - 10);
    memcpy(output, base, base_len);
    output[base_len] = '\0';
    
    // Add extension based on mode. The base length leaves room for the
    // longest extension and its terminator, so this copy is bounded.
    const char* extension;
    switch (mode) {
        case EMIT_BYTECODE:
            extension = ".vjbc";
            break;
        case EMIT_IR:
            extension = ".ir";
            break;
        case EMIT_ASM:
            extension = ".s";
            break;
        case EMIT_LLVM:
            extension = ".ll";
            break;
        case EMIT_OBJ:
            extension = ".o";
            break;
        default:
            extension = "";
            break;
    }
    size_t const extension_length = strlen(extension);
    memcpy(output + base_len, extension, extension_length + 1);
    
    return output;
}

static bool write_file(const char* filename, const void* data, size_t size) {
    FILE* file = fopen(filename, "wb");
    if (!file) {
        fprintf(stderr, "Error: Could not open output file '%s'\n", filename);
        return false;
    }

    size_t const written = fwrite(data, 1, size, file);
    fclose(file);
    
    if (written != size) {
        fprintf(stderr, "Error: Could not write all data to '%s'\n", filename);
        return false;
    }
    
    return true;
}

// ============================================================================
// Compilation Phases
// ============================================================================

static void apply_optimization(CompilerOptions* opts, IRModule* ir_module) {
    if (opts->opt_level <= OPT_LEVEL_0) return;
    VjOptLevel level = VJ_OPT_O0;
    switch (opts->opt_level) {
        case OPT_LEVEL_1: level = VJ_OPT_O1; break;
        case OPT_LEVEL_2: level = VJ_OPT_O2; break;
        case OPT_LEVEL_3: level = VJ_OPT_O3; break;
        case OPT_LEVEL_S: level = VJ_OPT_OS; break;
        default: break;
    }
    VjOptimizerConfig const config = vj_optimizer_config_for_level(level);
    VjOptimizer* optimizer = vj_optimizer_create(&config);
    if (optimizer != nullptr) {
        vj_optimizer_run_ir_module(optimizer, ir_module);
        if (opts->verbose) printf("     Applied optimization passes\n");
        vj_optimizer_destroy(optimizer);
    }
}

static int emit_bytecode_file(CompilerOptions* opts, const char* filename,
                              IRModule* ir_module) {
    if (opts->verbose) printf("  [5/5] Bytecode generation...\n");
    BCModule* module = bc_emit_module(ir_module);
    if (module == nullptr) {
        fprintf(stderr, "Error: Bytecode generation failed\n");
        return 1;
    }
    if (opts->verbose) printf("     Generated %zu bytes of bytecode\n", module->code_size);
    const char* output = opts->output_file ? opts->output_file
        : generate_output_filename(filename, EMIT_BYTECODE);
    size_t serialized_size = 0;
    uint8_t* serialized = bc_serialize(module, &serialized_size);
    if (serialized == nullptr) {
        fprintf(stderr, "Error: Failed to serialize bytecode\n");
        bc_module_destroy(module);
        return 1;
    }
    if (!write_file(output, serialized, serialized_size)) {
        vj_heap_free(serialized);
        bc_module_destroy(module);
        return 1;
    }
    vj_heap_free(serialized);
    if (opts->verbose || opts->show_stats) {
        printf("\nCompilation successful!\n");
        printf("  Output: %s\n", output);
        printf("  Bytecode size: %zu bytes\n", serialized_size);
        if (opts->show_stats) {
            printf("  Functions: %zu\n", module->func_table.count);
            printf("  Constants: %zu\n", module->const_pool.count);
        }
    }
    bc_module_destroy(module);
    return 0;
}

static int emit_non_bytecode(CompilerOptions* opts, const char* filename,
                             IRModule* ir_module) {
    if (opts->opt_level > OPT_LEVEL_0 && opts->verbose) {
        printf("  [4/5] Optimization (level %d)...\n", static_cast<int>(opts->opt_level));
    }
    apply_optimization(opts, ir_module);
    const char* output = opts->output_file
        ? opts->output_file : generate_output_filename(filename, opts->emit_mode);
    if (opts->emit_mode == EMIT_IR) {
        if (opts->verbose) printf("  [5/5] IR text emission...\n");
        FILE* file = fopen(output, "w");
        if (file == nullptr) {
            fprintf(stderr, "Error: Could not open output file '%s'\n", output);
            return 1;
        }
        const bool success = ir_serialize_text(ir_module, file);
        fclose(file);
        if (!success) {
            fprintf(stderr, "Error: Failed to serialize IR to text\n");
            return 1;
        }
        if (opts->verbose) printf("\nIR emission successful!\n  Output: %s\n", output);
        return 0;
    }
#if VJ_HAS_LLVM
    if (opts->verbose) printf("  [5/5] Native code generation (LLVM)...\n");
    NativeCompiler* compiler = native_compiler_create();
    if (compiler == nullptr) {
        const char* error = native_codegen_backend_last_error();
        fprintf(stderr, "Error: Native compiler is unavailable: %s\n",
                error && error[0] ? error : "unknown backend loader failure");
        return 1;
    }
    NativeCompileOptions options = native_compiler_default_options();
    options.output_type = opts->emit_mode == EMIT_ASM ? NATIVE_OUTPUT_ASSEMBLY : NATIVE_OUTPUT_LLVM_IR;
    options.output_path = output;
    options.opt_level = static_cast<int>(opts->opt_level);
    options.debug_info = opts->debug_info;
    options.platform = parse_target_triple(opts->target_triple);
    native_compiler_set_options(compiler, &options);
    NativeCompileResult result = native_compile(compiler, ir_module);
    if (!result.success) {
        fprintf(stderr, "Error: Native compilation failed\n");
        if (result.error_message) fprintf(stderr, "  %s\n", result.error_message);
        native_compile_result_free(&result);
        native_compiler_destroy(compiler);
        return 1;
    }
    if (opts->verbose || opts->show_stats) {
        printf("\n%s emission successful!\n  Output: %s\n",
               opts->emit_mode == EMIT_ASM ? "Assembly" : "LLVM IR", output);
        if (opts->show_stats) printf("  Generated via LLVM backend\n");
    }
    native_compile_result_free(&result);
    native_compiler_destroy(compiler);
    return 0;
#else
    fprintf(stderr,
            "Error: %s emission requires VJ to be built with LLVM native backend support.\n"
            "       Rebuild VJ with target-compatible LLVM, or use --emit-ir or bytecode output.\n",
            opts->emit_mode == EMIT_ASM ? "Assembly" : "LLVM IR");
    return 1;
#endif
}

static SemanticAnalyzer* analyze_source(CompilerOptions* opts, const char* filename,
                                        Arena* arena, ASTProgram* ast,
                                        bool* check_only_completed) {
    if (opts->verbose) printf("  [2/5] Semantic analysis...\n");
    auto* type_context = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (type_context == nullptr || !type_context_init(type_context, arena)) {
        fprintf(stderr, "Error: Failed to create type context\n");
        return nullptr;
    }
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_context, arena);
    if (analyzer == nullptr) {
        fprintf(stderr, "Error: Failed to create semantic analyzer\n");
        return nullptr;
    }
    semantic_register_builtins(analyzer);
    const bool semantic_ok = semantic_analyze(analyzer, ast);
    if (!semantic_ok || analyzer->has_errors) {
        fprintf(stderr, "Semantic errors:\n");
        for (SemanticError const* error = analyzer->errors; error != nullptr; error = error->next) {
            fprintf(stderr, "  Line %u: %s\n", error->line, error->message);
        }
        semantic_analyzer_destroy(analyzer);
        return nullptr;
    }
    if (opts->verbose) printf("     Semantic analysis passed\n");
    *check_only_completed = opts->check_only;
    if (opts->check_only && opts->verbose) printf("Type checking complete. No errors.\n");
    (void)filename;
    return analyzer;
}

static int compile_to_bytecode(CompilerOptions* opts) {
    const char* filename = opts->input_files[0];
    
    // Read source file
    char* source = read_file(filename);
    if (!source) {
        return 1;
    }
    
    if (opts->verbose) {
        printf("Compiling %s...\n", filename);
    }
    
    // Create arena for memory allocation
    Arena* arena = arena_create(static_cast<size_t>(16) * 1024 * 1024);  // 16MB
    if (!arena) {
        fprintf(stderr, "Error: Out of memory\n");
        vj_heap_free(source);
        return 1;
    }
    
    // Phase 1: Lexical analysis and parsing
    if (opts->verbose) {
        printf("  [1/5] Parsing...\n");
    }
    
    Preprocessor* pp = preprocessor_create(arena);
    if (pp) {
        preprocessor_add_predefined_macros(pp, filename);
    }

    vj::parser::ParserSession* parser =
        vj::parser::ParserSession::create(source, arena, pp);
    ASTProgram* ast = parser ? parser->parse_program() : nullptr;

    if (!parser || parser->has_errors() || !ast) {
        fprintf(stderr, "Parse errors:\n");
        arena_destroy(arena);
        vj_heap_free(source);
        return 1;
    }
    
    if (opts->verbose) {
        printf("     Parsed %zu declarations\n", ast->decl_count);
    }
    
    bool check_only_completed = false;
    SemanticAnalyzer* analyzer = analyze_source(
        opts, filename, arena, ast, &check_only_completed);
    if (analyzer == nullptr) {
        arena_destroy(arena);
        vj_heap_free(source);
        return 1;
    }
    if (check_only_completed) {
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        vj_heap_free(source);
        return 0;
    }
    
    // Phase 3: IR generation
    if (opts->verbose) {
        printf("  [3/5] IR generation...\n");
    }
    
    IRBuilder* ir_builder = ir_builder_create(filename);
    if (!ir_builder) {
        fprintf(stderr, "Error: Failed to create IR builder\n");
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        vj_heap_free(source);
        return 1;
    }

    bool const ir_ok =
        ir_builder_build_program(ir_builder, ast, analyzer->symbol_table, analyzer->module_loader);

    if (!ir_ok || ir_builder_has_error(ir_builder)) {
        fprintf(stderr, "Error: IR generation failed: %s\n", 
                ir_builder_get_error(ir_builder));
        ir_builder_destroy(ir_builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        vj_heap_free(source);
        return 1;
    }
    
    IRModule* ir_module = ir_builder_get_module(ir_builder);
    if (opts->verbose) {
        printf("     IR generated\n");
    }
    
    if (opts->emit_mode == EMIT_IR || opts->emit_mode == EMIT_ASM || opts->emit_mode == EMIT_LLVM) {
        const int emit_result = emit_non_bytecode(opts, filename, ir_module);
        ir_builder_destroy(ir_builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        vj_heap_free(source);
        return emit_result;
    }
    
    // Phase 4: Optimization
    if (opts->verbose) {
        printf("  [4/5] Optimization (level %d)...\n", static_cast<int>(opts->opt_level));
    }
    
    apply_optimization(opts, ir_module);
    
    const int bytecode_result = emit_bytecode_file(opts, filename, ir_module);
    ir_builder_destroy(ir_builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    vj_heap_free(source);
    return bytecode_result;
}

// ============================================================================
// CLI Argument Parsing
// ============================================================================

static void print_version(void) {
    printf("vjc %s\n", VJ_RELEASE_TAG);
    printf("Part of VJ Language Toolchain\n");
}

static void print_usage(const char* program) {
    printf("VJ Language Compiler\n\n");
    printf("Usage: %s [OPTIONS] <input.vj>\n\n", program);
    printf("Options:\n");
    printf("  -o <file>              Write output to <file>\n");
    printf("  -O<level>              Optimization level (0-3, s)\n");
    printf("                         -O0: No optimization (default)\n");
    printf("                         -O1: Basic optimization\n");
    printf("                         -O2: Standard optimization\n");
    printf("                         -O3: Aggressive optimization\n");
    printf("                         -Os: Optimize for size\n");
    printf("  -c                     Compile only, don't link\n");
    printf("  --check                Type check only, don't compile\n");
    printf("  --link                 Link bytecode files (.vjbc)\n");
    printf("  --emit-ir              Emit diagnostic IR listing\n");
    printf("  --emit-asm             Emit assembly code\n");
    printf("  --emit-llvm            Emit LLVM IR\n");
    printf("  --target <triple>      Cross-compile to target platform\n");
    printf("  -g                     Include debug information\n");
    printf("  -v, --verbose          Verbose output\n");
    printf("  -s, --stats            Show compilation statistics\n");
    printf("  -Werror                Treat warnings as errors\n");
    printf("  -h, --help             Show this help message\n");
    printf("  --version              Show version information\n");
    printf("\nSupported Targets:\n");
    printf("  x86_64-linux           Linux x86-64 (GNU)\n");
    printf("  x86_64-macos           macOS x86-64 (Intel)\n");
    printf("  x86_64-windows         Windows x86-64 (MSVC/MinGW)\n");
    printf("  aarch64-linux          Linux ARM64\n");
    printf("  aarch64-macos          macOS ARM64 (Apple Silicon)\n");
    printf("  wasm32                 WebAssembly 32-bit\n");
    printf("  host                   Current platform (default)\n");
    printf("\nExamples:\n");
    printf("  %s hello.vj                             Compile to hello.vjbc\n", program);
    printf("  %s -o program.vjbc main.vj              Specify output file\n", program);
    printf("  %s -O2 main.vj                          Compile with optimization\n", program);
    printf("  %s --check main.vj                      Type check only\n", program);
    printf("  %s --emit-ir main.vj                    Emit diagnostic IR listing\n", program);
    printf("  %s --emit-asm --target x86_64-linux main.vj  Cross-compile to Linux\n", program);
    printf("  %s --emit-asm --target aarch64-macos main.vj Cross-compile to macOS ARM64\n", program);
    printf("  %s --link mod1.vjbc mod2.vjbc           Link bytecode files\n", program);
    printf("\nOutput Formats:\n");
    printf("  .vjbc      VJ bytecode (default)\n");
    printf("  .ir        Intermediate representation\n");
    printf("  .s         Assembly code\n");
    printf("  .ll        LLVM IR\n");
    printf("  .o         Object file\n");
}

int main(int argc, char** argv) {
    CompilerOptions opts = {
        .input_files = nullptr,
        .input_file_count = 0,
        .output_file = nullptr,
        .emit_mode = EMIT_BYTECODE,
        .opt_level = OPT_LEVEL_0,
        .target_triple = nullptr,
        .compile_only = false,
        .check_only = false,
        .link_mode = false,
        .verbose = false,
        .show_stats = false,
        .debug_info = false,
        .warnings_as_errors = false,
    };
    
    // Parse command-line arguments
    static struct option long_options[] = {{"check", no_argument, nullptr, 'C'},
                                           {"link", no_argument, nullptr, 'K'},
                                           {"emit-ir", no_argument, nullptr, 'I'},
                                           {"emit-asm", no_argument, nullptr, 'A'},
                                           {"emit-llvm", no_argument, nullptr, 'L'},
                                           {"target", required_argument, nullptr, 't'},
                                           {"verbose", no_argument, nullptr, 'v'},
                                           {"stats", no_argument, nullptr, 's'},
                                           {"help", no_argument, nullptr, 'h'},
                                           {"version", no_argument, nullptr, 'V'},
                                           {nullptr, 0, nullptr, 0}};

    int opt;
    int option_index = 0;
    
    while ((opt = getopt_long(argc, argv, "o:O:cgvshV", long_options, &option_index)) != -1) { // NOLINT(concurrency-mt-unsafe): single-threaded CLI parsing
        switch (opt) {
            case 'o':
                opts.output_file = optarg;
                break;
            case 'O':
                if (optarg[0] == 's' || optarg[0] == 'S') {
                    opts.opt_level = OPT_LEVEL_S;
                } else {
                    char* level_end = nullptr;
                    errno = 0;
                    long const parsed_level = std::strtol(optarg, &level_end, 10);
                    if (level_end == optarg || *level_end != '\0' || errno == ERANGE ||
                        parsed_level < 0 || parsed_level > 3) {
                        fprintf(stderr, "Error: Invalid optimization level '%s'\n", optarg);
                        return 1;
                    }
                    opts.opt_level = static_cast<OptLevel>(parsed_level);
                }
                break;
            case 'c':
                opts.compile_only = true;
                break;
            case 'C':  // --check
                opts.check_only = true;
                break;
            case 'K':  // --link
                opts.link_mode = true;
                break;
            case 'I':  // --emit-ir
                opts.emit_mode = EMIT_IR;
                break;
            case 'A':  // --emit-asm
                opts.emit_mode = EMIT_ASM;
                break;
            case 'L':  // --emit-llvm
                opts.emit_mode = EMIT_LLVM;
                break;
            case 't':  // --target
                opts.target_triple = optarg;
                break;
            case 'g':
                opts.debug_info = true;
                break;
            case 'v':
                opts.verbose = true;
                break;
            case 's':
                opts.show_stats = true;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            case 'V':
                print_version();
                return 0;
            default:
                fprintf(stderr, "Try '%s --help' for more information.\n", argv[0]);
                return 1;
        }
    }
    
    // Check for input file(s)
    if (optind >= argc) {
        fprintf(stderr, "Error: No input file specified\n");
        fprintf(stderr, "Try '%s --help' for more information.\n", argv[0]);
        return 1;
    }
    
    // Collect all remaining arguments as input files
    opts.input_files = (const char**)&argv[optind];
    opts.input_file_count = argc - optind;
    
    // Link mode: allow multiple .vjbc files
    if (opts.link_mode) {
        // Verify all inputs are .vjbc files
        for (size_t i = 0; i < opts.input_file_count; i++) {
            const char* ext = strrchr(opts.input_files[i], '.');
            if (!ext || strcmp(ext, ".vjbc") != 0) {
                fprintf(stderr, "Error: Link mode requires .vjbc files, got: %s\n", 
                        opts.input_files[i]);
                return 1;
            }
        }
        
        if (opts.input_file_count < 2) {
            fprintf(stderr, "Error: Link mode requires at least 2 .vjbc files\n");
            return 1;
        }
        
        // Perform linking
        LinkerOptions linker_opts = linker_options_default();
        linker_opts.verbose = opts.verbose;
        
        const char* output = opts.output_file ? opts.output_file : "a.out.vjbc";
        
        if (opts.verbose) {
            printf("Linking %zu bytecode files -> %s\n", opts.input_file_count, output);
        }

        bool const success =
            linker_link_files(opts.input_files, opts.input_file_count, output, linker_opts);

        return success ? 0 : 1;
    }
    
    // Normal compilation mode: only one source file
    if (opts.input_file_count > 1) {
        fprintf(stderr, "Error: Multiple source files require --link mode\n");
        fprintf(stderr, "Hint: Compile each file separately, then use --link\n");
        return 1;
    }
    
    const char* input_file = opts.input_files[0];
    
    // Verify input file exists and has .vj extension
    const char* ext = strrchr(input_file, '.');
    if (!ext || strcmp(ext, ".vj") != 0) {
        fprintf(stderr, "Warning: Input file doesn't have .vj extension\n");
    }
    
    // Remove the temporary assignment
    // opts.input_file = argv[optind]; (this line is now gone)
    
    // Compile
    return compile_to_bytecode(&opts);
}
