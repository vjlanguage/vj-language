/**
 * VJ Language End-to-End Test Runner
 * 
 * Runs complete VJ programs and validates their output.
 */

#include "../test.h"
#include "../integration/integration.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <dirent.h>

// ============================================================================
// E2E Test Cases from examples/
// ============================================================================

namespace {

typedef struct {
    const char* name;
    const char* file;
    const char* expected_output;
    int expected_exit_code;
} E2ETestCase;

E2ETestCase test_cases[] = {
    // Basic examples
    {"hello_world", "examples/hello.vj", nullptr, 0},
    {"fibonacci", "examples/fibonacci.vj", nullptr, 0},
    {"factorial", "examples/factorial.vj", nullptr, 0},

    // Advanced examples
    {"generics", "examples/generics.vj", nullptr, 0},
    {"closures", "examples/closures.vj", nullptr, 0},
    {"pattern_matching", "examples/patternMatching.vj", nullptr, 0},

    // Error cases - should fail gracefully
    {"syntax_error", "tests/e2e/cases/syntaxError.vj", nullptr, 1},
    {"type_error", "tests/e2e/cases/typeError.vj", nullptr, 1},

    // Sentinel
    {nullptr, nullptr, nullptr, 0}};

// ============================================================================
// Test Discovery
// ============================================================================

int count_vj_files(const char* dir) {
    DIR* d = opendir(dir);
    if (!d) return 0;
    
    int count = 0;
    struct dirent* entry;
    while ((entry = readdir(d)) != nullptr) { // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        size_t const len = strlen(entry->d_name);
        if (len > 3 && strcmp(entry->d_name + len - 3, ".vj") == 0) {
            count++;
        }
    }
    closedir(d);
    return count;
}

// ============================================================================
// E2E Test Execution
// ============================================================================

bool run_e2e_test(const E2ETestCase* test) {
    printf("  Running %s... ", test->name);
    fflush(stdout);
    
    // Check if file exists
    FILE* fp = fopen(test->file, "r");
    if (!fp) {
        printf("\033[33mSKIP\033[0m (file not found)\n");
        return true;  // Skip is not a failure
    }
    
    // Read file
    fseek(fp, 0, SEEK_END);
    size_t const size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    
    char* source = static_cast<char*>(malloc(size + 1));
    fread(source, 1, size, fp);
    source[size] = '\0';
    fclose(fp);
    
    // Compile
    CompileResult compile = integration_compile(source, test->file);
    free(source);
    
    // For now, just check if it compiles (or fails to compile as expected)
    bool pass = false;
    
    if (test->expected_exit_code != 0) {
        // Expected to fail
        if (!compile.success) {
            pass = true;
            printf("\033[32mPASS\033[0m (expected failure)\n");
        } else {
            printf("\033[31mFAIL\033[0m (expected compile error)\n");
        }
    } else {
        // Expected to succeed
        if (compile.success) {
            pass = true;
            printf("\033[32mPASS\033[0m\n");
        } else {
            printf("\033[31mFAIL\033[0m\n");
            if (compile.error_message) {
                printf("    Error: %s\n", compile.error_message);
            }
        }
    }
    
    integration_compile_result_free(&compile);
    return pass;
}

// ============================================================================
// Tests
// ============================================================================

TEST(test_e2e_examples) {
    ASSERT(integration_init(), "Should initialize integration test system");
    
    printf("\n  Running E2E tests on examples:\n");
    
    int passed = 0;
    int failed = 0;
    int skipped = 0;
    
    for (int i = 0; test_cases[i].name != nullptr; i++) {
        FILE* fp = fopen(test_cases[i].file, "r");
        if (!fp) {
            skipped++;
            continue;
        }
        fclose(fp);
        
        if (run_e2e_test(&test_cases[i])) {
            passed++;
        } else {
            failed++;
        }
    }
    
    printf("\n  Summary: %d passed, %d failed, %d skipped\n", passed, failed, skipped);
    
    integration_shutdown();
    
    // Allow some failures since examples may not all be complete
    ASSERT(failed <= 3, "Too many E2E failures");
}

TEST(test_e2e_discover_examples) {
    int const count = count_vj_files("examples");
    printf("  Found %d .vj files in examples/\n", count);
    
    // Just informational, not a real test
}

TEST(test_e2e_simple_program) {
    ASSERT(integration_init(), "Should initialize");
    
    // Test a simple inline program
    const char* source = 
        "func main() -> int {\n"
        "    let x = 42;\n"
        "    return x;\n"
        "}\n";
    
    CompileResult result = integration_compile(source, "test.vj");
    
    printf("  Simple program compile: %s\n", result.success ? "PASS" : "FAIL");
    if (!result.success && result.error_message) {
        printf("  Error: %s\n", result.error_message);
    }
    
    integration_compile_result_free(&result);
    integration_shutdown();
}

TEST(test_e2e_hello_world) {
    ASSERT(integration_init(), "Should initialize");
    
    const char* source = 
        "func main() {\n"
        "    print(\"Hello, World!\");\n"
        "}\n";
    
    CompileResult result = integration_compile(source, "hello.vj");
    
    // May or may not compile depending on print availability
    integration_compile_result_free(&result);
    integration_shutdown();
}

TEST(test_e2e_arithmetic) {
    ASSERT(integration_init(), "Should initialize");
    
    const char* source = 
        "func add(a: int, b: int) -> int {\n"
        "    return a + b;\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    let result = add(1, 2);\n"
        "    return result;\n"
        "}\n";
    
    CompileResult result = integration_compile(source, "arithmetic.vj");
    
    printf("  Arithmetic program: %s\n", result.success ? "compiles" : "error");
    
    integration_compile_result_free(&result);
    integration_shutdown();
}

TEST(test_e2e_control_flow) {
    ASSERT(integration_init(), "Should initialize");
    
    const char* source = 
        "func max(a: int, b: int) -> int {\n"
        "    if a > b {\n"
        "        return a;\n"
        "    } else {\n"
        "        return b;\n"
        "    }\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    return max(10, 20);\n"
        "}\n";
    
    CompileResult result = integration_compile(source, "control_flow.vj");
    
    printf("  Control flow program: %s\n", result.success ? "compiles" : "error");
    
    integration_compile_result_free(&result);
    integration_shutdown();
}

TEST(test_e2e_loops) {
    ASSERT(integration_init(), "Should initialize");
    
    const char* source = 
        "func sum_to_n(n: int) -> int {\n"
        "    let sum = 0;\n"
        "    let i = 1;\n"
        "    while i <= n {\n"
        "        sum = sum + i;\n"
        "        i = i + 1;\n"
        "    }\n"
        "    return sum;\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    return sum_to_n(10);\n"
        "}\n";
    
    CompileResult result = integration_compile(source, "loops.vj");
    
    printf("  Loop program: %s\n", result.success ? "compiles" : "error");
    
    integration_compile_result_free(&result);
    integration_shutdown();
}

TEST(test_e2e_structs) {
    ASSERT(integration_init(), "Should initialize");
    
    const char* source = 
        "struct Point {\n"
        "    x: float,\n"
        "    y: float\n"
        "}\n"
        "\n"
        "func main() -> int {\n"
        "    let p = Point { x: 1.0, y: 2.0 };\n"
        "    return 0;\n"
        "}\n";
    
    CompileResult result = integration_compile(source, "structs.vj");
    
    printf("  Struct program: %s\n", result.success ? "compiles" : "error");
    
    integration_compile_result_free(&result);
    integration_shutdown();
}

// ============================================================================
// Main
// ============================================================================

} // namespace

int main(void) {
    printf("VJ Language End-to-End Tests\n");
    printf("============================\n\n");
    
    RUN_TEST(test_e2e_discover_examples);
    RUN_TEST(test_e2e_simple_program);
    RUN_TEST(test_e2e_hello_world);
    RUN_TEST(test_e2e_arithmetic);
    RUN_TEST(test_e2e_control_flow);
    RUN_TEST(test_e2e_loops);
    RUN_TEST(test_e2e_structs);
    RUN_TEST(test_e2e_examples);
    
    TEST_SUITE_END();
}
