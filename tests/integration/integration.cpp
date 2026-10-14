/**
 * VJ Language Integration Test Implementation
 */

#include "integration.h"
#include <_string.h>
#include "vj/ast.hpp"
#include <cstdint>
#include <sys/_types/_timeval.h>
#include <dirent.h>
#include "../parser/llstar_test_helpers.h"
#include "vj/ir.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
#include "vj/vm.hpp"
extern "C" {
#include "vj/ir_builder.hpp"
#include "vj/bytecode.hpp"
}

#include <cstdio>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <sys/time.h>
#include <dirent.h>

// ============================================================================
// Globals
// ============================================================================

static bool g_initialized = false;

static int parse_decimal(const char* text) {
    if (text == nullptr) return 0;
    errno = 0;
    char* end = nullptr;
    long const value = strtol(text, &end, 10);
    if (end == text || errno == ERANGE || value < INT_MIN || value > INT_MAX) {
        return 0;
    }
    return static_cast<int>(value);
}

// ============================================================================
// Initialization
// ============================================================================

bool integration_init(void) {
    if (g_initialized) return true;
    g_initialized = true;
    return true;
}

void integration_shutdown(void) {
    g_initialized = false;
}

// ============================================================================
// Compilation
// ============================================================================

CompileResult integration_compile(const char* source, const char* filename) {
    CompileResult result = {};

    Arena* arena = arena_create(16 * static_cast<size_t>(1024) * 1024);  // 16MB
    if (!arena) {
        result.error_message = strdup("Out of memory");
        return result;
    }

    // Lexer
    Lexer lexer = {};
    lexer_init(&lexer, source);

    // Parser
    LLStarParser* parser = llstar_parser_create(source, arena);
    if (!parser) {
        result.error_message = strdup("Failed to create parser");
        arena_destroy(arena);
        return result;
    }

    ASTProgram* ast = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    if (!ast || llstar_has_errors(parser)) {
        const char* error = llstar_error_message(parser);
        result.error_message = strdup(error ? error : "Parser failed to parse source");
        arena_destroy(arena);
        return result;
    }

    // Semantic analysis
    TypeContext type_context = {};
    if (!type_context_init(&type_context, arena)) {
        result.error_message = strdup("Failed to initialize type context");
        arena_destroy(arena);
        return result;
    }

    SemanticAnalyzer* analyzer =
        semantic_analyzer_create(nullptr, &type_context, arena);
    if (!analyzer) {
        result.error_message = strdup("Failed to create semantic analyzer");
        arena_destroy(arena);
        return result;
    }

    semantic_register_builtins(analyzer);
    if (!semantic_analyze(analyzer, ast) || semantic_has_errors(analyzer)) {
        const SemanticError* error = semantic_first_error(analyzer);
        result.error_message = strdup(error && error->message ? error->message :
                                      "Semantic analysis failed");
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return result;
    }

    // IR generation
    IRBuilder* ir_builder = ir_builder_create(filename ? filename : "integration");
    if (!ir_builder) {
        result.error_message = strdup("Failed to create IR builder");
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return result;
    }

    if (!ir_builder_build_program(ir_builder, ast, analyzer->symbol_table, nullptr)) {
        result.error_message = strdup(ir_builder_get_error(ir_builder));
        ir_builder_destroy(ir_builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return result;
    }

    IRModule* ir_module = ir_builder_get_module(ir_builder);
    ir_builder_destroy(ir_builder);
    semantic_analyzer_destroy(analyzer);
    if (!ir_module) {
        result.error_message = strdup("Failed to generate IR");
        arena_destroy(arena);
        return result;
    }

    // Generate bytecode from IR
    BCModule* bc_module = bc_emit_module(ir_module);
    if (!bc_module) {
        result.error_message = strdup("Failed to generate bytecode");
        arena_destroy(arena);
        return result;
    }

    // Serialize bytecode for result
    // For now, just indicate success - actual bytecode serialization would go here
    result.success = true;
    result.ir_output = strdup("IR generated successfully");

    result.bytecode = (uint8_t*)bc_module;
    result.bytecode_size = sizeof(BCModule*);
    result.arena = arena;

    return result;
}

void integration_compile_result_free(CompileResult* result) {
    if (!result) return;
    free(result->ir_output);
    free(result->wasm_output);
    if (result->bytecode) {
        bc_module_destroy((BCModule*)result->bytecode);
    }
    if (result->arena) {
        arena_destroy((Arena*)result->arena);
        result->arena = nullptr;
    }
    free(result->error_message);
    memset(result, 0, sizeof(*result));
}

// ============================================================================
// Execution
// ============================================================================

ExecResult integration_execute(
    const void* bytecode,
    size_t bytecode_size,
    const char** args,
    size_t arg_count,
    const char* stdin_input,
    int timeout_ms
) {
    ExecResult result = {};
    (void)bytecode_size;
    (void)args;
    (void)arg_count;
    (void)stdin_input;
    (void)timeout_ms;

    if (!bytecode) {
        result.success = false;
        result.exit_code = 1;
        result.stdout_output = strdup("");
        result.stderr_output = strdup("No bytecode provided");
        return result;
    }

    // The bytecode pointer is actually a BCModule*
    BCModule* bc_module = (BCModule*)bytecode;

    // Create VM
    VjVM* vm = vj_vm_create();
    if (!vm) {
        result.success = false;
        result.exit_code = 1;
        result.stdout_output = strdup("");
        result.stderr_output = strdup("Failed to create VM");
        return result;
    }

    // Load module into VM
    VjResult const load_result = vj_vm_load_module(vm, bc_module);
    if (VJ_ERROR(load_result)) {
        result.success = false;
        result.exit_code = (int)load_result;
        result.stdout_output = strdup("");
        result.stderr_output = strdup("Failed to load module into VM");
        vj_vm_destroy(vm);
        return result;
    }

    // Run the VM
    VjResult const run_result = vj_vm_run(vm);

    result.success = VJ_OK(run_result);
    result.exit_code = (int)run_result;
    result.stdout_output = strdup("");  // TODO: Capture actual VM output
    result.stderr_output = strdup("");

    vj_vm_destroy(vm);
    return result;
}

void integration_exec_result_free(ExecResult* result) {
    if (!result) return;
    free(result->stdout_output);
    free(result->stderr_output);
}

// ============================================================================
// Test Running
// ============================================================================

static int64_t get_time_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return (tv.tv_sec * 1000LL) + (tv.tv_usec / 1000LL);
}

IntegrationResult integration_run_test(const IntegrationTest* test) {
    IntegrationResult result = {};

    if (!test) {
        result.failure_reason = "Null test";
        return result;
    }

    const char* source = test->source;
    char* file_source = nullptr;

    // Load source from file if needed
    if (!source && test->source_file) {
        FILE* fp = fopen(test->source_file, "r");
        if (!fp) {
            result.failure_reason = "Could not open source file";
            return result;
        }

        fseek(fp, 0, SEEK_END);
        size_t const size = ftell(fp);
        fseek(fp, 0, SEEK_SET);

        file_source = static_cast<char*>(malloc(size + 1));
        fread(file_source, 1, size, fp);
        file_source[size] = '\0';
        fclose(fp);

        source = file_source;
    }

    if (!source) {
        result.failure_reason = "No source code";
        return result;
    }

    // Compile
    int64_t const compile_start = get_time_ms();
    CompileResult compile = integration_compile(source, test->name ? test->name : "test.vj");
    result.compile_time_ms = (int)(get_time_ms() - compile_start);

    // Check expectations
    switch (test->expect) {
        case EXPECT_COMPILE_ERROR:
            if (compile.success) {
                result.failure_reason = "Expected compile error but compilation succeeded";
            } else if (test->expected_error &&
                       (!compile.error_message ||
                        !strstr(compile.error_message, test->expected_error))) {
                result.failure_reason = "Compile error message does not match";
                result.actual_error = compile.error_message ? strdup(compile.error_message) : nullptr;
            } else {
                result.passed = true;
            }
            break;

        case EXPECT_SUCCESS:
        case EXPECT_OUTPUT:
        case EXPECT_EXIT_CODE:
        case EXPECT_RUNTIME_ERROR:
            if (!compile.success) {
                result.failure_reason = "Compilation failed";
                result.actual_error = compile.error_message ? strdup(compile.error_message) : nullptr;
            } else {
                // Execute
                int64_t const run_start = get_time_ms();
                ExecResult exec = integration_execute(
                    compile.bytecode, compile.bytecode_size,
                    test->args, test->arg_count,
                    test->stdin_input,
                    test->timeout_ms > 0 ? test->timeout_ms : 5000
                );
                result.run_time_ms = (int)(get_time_ms() - run_start);
                result.actual_exit_code = exec.exit_code;
                result.actual_output = exec.stdout_output ? strdup(exec.stdout_output) : nullptr;

                if (test->expect == EXPECT_OUTPUT) {
                    if (!exec.stdout_output ||
                        strcmp(exec.stdout_output, test->expected_output) != 0) {
                        result.failure_reason = "Output does not match";
                    } else {
                        result.passed = true;
                    }
                } else if (test->expect == EXPECT_EXIT_CODE) {
                    if (exec.exit_code != test->expected_exit_code) {
                        result.failure_reason = "Exit code does not match";
                    } else {
                        result.passed = true;
                    }
                } else if (test->expect == EXPECT_RUNTIME_ERROR) {
                    if (exec.success) {
                        result.failure_reason = "Expected runtime error but execution succeeded";
                    } else {
                        result.passed = true;
                    }
                } else {
                    result.passed = exec.success;
                    if (!result.passed) {
                        result.failure_reason = "Execution failed";
                    }
                }

                integration_exec_result_free(&exec);
            }
            break;
    }

    integration_compile_result_free(&compile);
    free(file_source);

    return result;
}

void integration_result_free(IntegrationResult* result) {
    if (!result) return;
    free(result->actual_output);
    free(result->actual_error);
}

// ============================================================================
// Test Discovery
// ============================================================================

static char* trim_owned_text(char* text) {
    if (text == nullptr) return nullptr;
    size_t const leading = strspn(text, " ");
    memmove(text, text + leading, strlen(text + leading) + 1);
    return text;
}

IntegrationTest* integration_discover_test(const char* filepath) {
    FILE* fp = fopen(filepath, "r");
    if (!fp) return nullptr;

    IntegrationTest* test = static_cast<IntegrationTest*>(calloc(1, sizeof(IntegrationTest)));
    if (!test) {
        fclose(fp);
        return nullptr;
    }

    test->source_file = strdup(filepath);
    test->expect = EXPECT_SUCCESS;  // Default

    // Read file and parse metadata comments
    fseek(fp, 0, SEEK_END);
    size_t size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    char* content = static_cast<char*>(malloc(size + 1));
    fread(content, 1, size, fp);
    content[size] = '\0';
    fclose(fp);

    // Parse special comments
    char const* line = strtok(content, "\n"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    while (line) {
        if (strncmp(line, "// TEST:", 8) == 0) {
            test->name = trim_owned_text(strdup(line + 8));
        } else if (strncmp(line, "// EXPECT:", 10) == 0) {
            const char* expect = line + 10;
            while (*expect == ' ') expect++;
            if (strncmp(expect, "success", 7) == 0) {
                test->expect = EXPECT_SUCCESS;
            } else if (strncmp(expect, "compile_error", 13) == 0) {
                test->expect = EXPECT_COMPILE_ERROR;
            } else if (strncmp(expect, "runtime_error", 13) == 0) {
                test->expect = EXPECT_RUNTIME_ERROR;
            } else if (strncmp(expect, "output", 6) == 0) {
                test->expect = EXPECT_OUTPUT;
            } else if (strncmp(expect, "exit_code", 9) == 0) {
                test->expect = EXPECT_EXIT_CODE;
            }
        } else if (strncmp(line, "// OUTPUT:", 10) == 0) {
            test->expected_output = trim_owned_text(strdup(line + 10));
        } else if (strncmp(line, "// EXIT:", 8) == 0) {
            test->expected_exit_code = parse_decimal(line + 8);
        } else if (strncmp(line, "// ERROR:", 9) == 0) {
            test->expected_error = trim_owned_text(strdup(line + 9));
        }
        line = strtok(nullptr, "\n"); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
    }

    free(content);

    // Re-read full source
    fp = fopen(filepath, "r");
    if (fp) {
        fseek(fp, 0, SEEK_END);
        size = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        char* source = static_cast<char*>(malloc(size + 1));
        fread(source, 1, size, fp);
        source[size] = '\0';
        fclose(fp);
        test->source = source;
    }

    return test;
}

// ============================================================================
// Suite Running
// ============================================================================

IntegrationSuiteResult integration_run_directory(const char* dir) {
    IntegrationSuiteResult suite = {};

    DIR* d = opendir(dir);
    if (!d) return suite;

    // Count .vj files
    struct dirent* entry;
    while ((entry = readdir(d)) != nullptr) { // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        size_t const len = strlen(entry->d_name);
        if (len > 3 && strcmp(entry->d_name + len - 3, ".vj") == 0) {
            suite.total++;
        }
    }

    if (suite.total == 0) {
        closedir(d);
        return suite;
    }

    suite.results = static_cast<IntegrationResult*>(
        calloc(suite.total, sizeof(IntegrationResult)));
    rewinddir(d);

    size_t idx = 0;
    while ((entry = readdir(d)) != nullptr && idx < suite.total) { // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        size_t const len = strlen(entry->d_name);
        if (len > 3 && strcmp(entry->d_name + len - 3, ".vj") == 0) {
            char filepath[512];
            snprintf(filepath, sizeof(filepath), "%s/%s", dir, entry->d_name);

            IntegrationTest* test = integration_discover_test(filepath);
            if (test) {
                printf("Running: %s... ", test->name ? test->name : entry->d_name);
                fflush(stdout);

                suite.results[idx] = integration_run_test(test);

                if (suite.results[idx].passed) {
                    printf("\033[32mPASS\033[0m\n");
                    suite.passed++;
                } else {
                    printf("\033[31mFAIL\033[0m");
                    if (suite.results[idx].failure_reason) {
                        printf(" (%s)", suite.results[idx].failure_reason);
                    }
                    printf("\n");
                    suite.failed++;
                }

                // Free test (but not results)
                free((void*)test->source);
                free((void*)test->source_file);
                free((void*)test->name);
                free((void*)test->expected_output);
                free((void*)test->expected_error);
                free(test);
            } else {
                printf("Skipping: %s (could not parse)\n", entry->d_name);
                suite.skipped++;
            }

            idx++;
        }
    }

    closedir(d);
    return suite;
}

void integration_suite_result_free(IntegrationSuiteResult* result) {
    if (!result) return;
    for (size_t i = 0; i < result->total; i++) {
        integration_result_free(&result->results[i]);
    }
    free(result->results);
}
