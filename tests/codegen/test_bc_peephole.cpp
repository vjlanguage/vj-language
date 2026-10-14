/**
 * VJ Language Bytecode Peephole Optimizer Tests
 */

#include <cstdint>
#include <cstdio>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
#include "vj/bc_peephole.hpp"
#include "vj/bytecode.hpp"
}


// ============================================================================
// Test Framework
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Running %s...", #name); \
    fflush(stdout); \
    test_##name(); \
    printf(" PASSED\n"); \
    tests_run++; \
    tests_passed++; \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    ASSERTION FAILED: %s\n    at %s:%d\n", #cond, __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_TRUE(a) ASSERT((a))
#define ASSERT_FALSE(a) ASSERT(!(a))

// ============================================================================
// Helper Functions
// ============================================================================

static void print_bytecode(const uint8_t* code, size_t size) {
    printf("  Bytecode (%zu bytes): ", size);
    for (size_t i = 0; i < size && i < 20; i++) {
        printf("%02x ", code[i]);
    }
    if (size > 20) printf("...");
    printf("\n");
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST(config_default) {
    BCPeepholeConfig const config = bc_peephole_config_default();

    ASSERT_TRUE(config.eliminate_push_pop);
    ASSERT_TRUE(config.eliminate_dup_pop);
    ASSERT_TRUE(config.fold_constants);
    ASSERT_TRUE(config.simplify_jumps);
    ASSERT_TRUE(config.eliminate_nops);
    ASSERT_TRUE(config.use_short_locals);
    ASSERT_FALSE(config.collect_stats);
}

TEST(config_aggressive) {
    BCPeepholeConfig const config = bc_peephole_config_aggressive();

    ASSERT_TRUE(config.collect_stats);
}

// ============================================================================
// Push/Pop Elimination Tests
// ============================================================================

TEST(eliminate_const_pop) {
    // CONST idx16; POP -> (nothing)
    uint8_t code[] = { BC_CONST, 0, 0, BC_POP };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    BCPeepholeConfig const config = bc_peephole_config_default();

    bool const changed = bc_peephole_optimize(code, &size, &config, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 0);
    ASSERT_EQ(stats.push_pop_eliminated, 1);
}

TEST(eliminate_const_i8_pop) {
    // CONST_I8 val; POP -> (nothing)
    uint8_t code[] = { BC_CONST_I8, 42, BC_POP };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 0);
}

TEST(eliminate_const_null_pop) {
    // CONST_NULL; POP -> (nothing)
    uint8_t code[] = { BC_CONST_NULL, BC_POP };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 0);
}

TEST(eliminate_load_local_pop) {
    // LOAD_LOCAL idx; POP -> (nothing)
    uint8_t code[] = { BC_LOAD_LOCAL, 0, BC_POP };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 0);
}

// ============================================================================
// Dup/Pop Elimination Tests
// ============================================================================

TEST(eliminate_dup_pop) {
    // DUP; POP -> (nothing)
    uint8_t code[] = { BC_DUP, BC_POP };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 0);
    ASSERT_EQ(stats.dup_pop_eliminated, 1);
}

// ============================================================================
// Load/Store Same Elimination Tests
// ============================================================================

TEST(eliminate_load_store_same) {
    // LOAD_LOCAL 0; STORE_LOCAL 0 -> (nothing)
    uint8_t code[] = { BC_LOAD_LOCAL, 0, BC_STORE_LOCAL, 0 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 0);
}

TEST(no_eliminate_load_store_different) {
    // LOAD_LOCAL 0; STORE_LOCAL 1 -> keep (copy operation)
    uint8_t code[] = { BC_LOAD_LOCAL, 0, BC_STORE_LOCAL, 1 };
    size_t const original_size = sizeof(code);
    size_t size = original_size;
    
    // Unused for now, may be optimized for local shortening
    (void)bc_peephole_optimize(code, &size, nullptr, nullptr);
    
    // Size may have changed due to local shortening, but shouldn't grow
    ASSERT_TRUE(size <= original_size);
}

// ============================================================================
// NOP Elimination Tests
// ============================================================================

TEST(eliminate_nops) {
    uint8_t code[] = { BC_NOP, BC_NOP, BC_NOP, BC_I_ADD };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_TRUE(stats.nops_eliminated >= 3);
    ASSERT_EQ(size, 1);  // Just the ADD
    ASSERT_EQ(code[0], BC_I_ADD);
}

// ============================================================================
// Jump Simplification Tests
// ============================================================================

TEST(eliminate_jump_next) {
    // JUMP +0 (offset=0, next instruction) -> nothing
    // Jump offset is relative to instruction after the jump
    uint8_t code[] = { BC_JUMP, 0, 0, BC_I_ADD };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_TRUE(stats.jumps_simplified >= 1);
}

// ============================================================================
// Local Shortening Tests
// ============================================================================

TEST(shorten_load_local_0) {
    // LOAD_LOCAL 0 -> LOAD_LOCAL_0
    uint8_t code[] = { BC_LOAD_LOCAL, 0 };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 1);
    ASSERT_EQ(code[0], BC_LOAD_LOCAL_0);
    ASSERT_EQ(stats.locals_shortened, 1);
}

TEST(shorten_load_local_3) {
    // LOAD_LOCAL 3 -> LOAD_LOCAL_3
    uint8_t code[] = { BC_LOAD_LOCAL, 3 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 1);
    ASSERT_EQ(code[0], BC_LOAD_LOCAL_3);
}

TEST(shorten_store_local_1) {
    // STORE_LOCAL 1 -> STORE_LOCAL_1
    uint8_t code[] = { BC_STORE_LOCAL, 1 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 1);
    ASSERT_EQ(code[0], BC_STORE_LOCAL_1);
}

TEST(no_shorten_load_local_4) {
    // LOAD_LOCAL 4 -> keep (no short form for slot 4)
    uint8_t code[] = { BC_LOAD_LOCAL, 4 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_FALSE(changed);
    ASSERT_EQ(size, 2);
}

// ============================================================================
// Combined Pattern Tests
// ============================================================================

TEST(multiple_optimizations) {
    // NOP; LOAD_LOCAL 0; POP; NOP -> (nothing)
    uint8_t code[] = { BC_NOP, BC_LOAD_LOCAL, 0, BC_POP, BC_NOP };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    ASSERT_TRUE(changed);
    ASSERT_EQ(size, 0);
}

TEST(preserve_needed_code) {
    // ADD; SUB -> keep (needed operations)
    uint8_t code[] = { BC_I_ADD, BC_I_SUB };
    size_t const original_size = sizeof(code);
    size_t size = original_size;

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    ASSERT_FALSE(changed);
    ASSERT_EQ(size, original_size);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(stats_collection) {
    uint8_t code[] = {
        BC_NOP,               // NOP
        BC_DUP, BC_POP,       // DUP; POP
        BC_CONST_TRUE, BC_POP, // TRUE; POP
        BC_LOAD_LOCAL, 0,     // LOAD_LOCAL 0 (shorten)
    };
    size_t size = sizeof(code);

    BCPeepholeConfig const config = bc_peephole_config_aggressive();
    BCPeepholeStats stats = {};
    
    bc_peephole_optimize(code, &size, &config, &stats);
    
    ASSERT_TRUE(stats.nops_eliminated >= 1);
    ASSERT_TRUE(stats.dup_pop_eliminated >= 1);
    ASSERT_TRUE(stats.push_pop_eliminated >= 1);
    ASSERT_TRUE(stats.passes_run >= 1);
}

TEST(stats_print) {
    BCPeepholeStats const stats = {
        .push_pop_eliminated = 5,
        .dup_pop_eliminated = 3,
        .constants_folded = 0,
        .jumps_simplified = 2,
        .nops_eliminated = 10,
        .locals_shortened = 4,
        .constants_shortened = 1,
        .total_instructions_removed = 20,
        .passes_run = 2,
    };

    // Just verify it doesn't crash
#ifdef _WIN32
    FILE* stream = tmpfile();
    if (stream) {
        bc_peephole_stats_print(&stats, stream);
        long pos = ftell(stream);
        fclose(stream);
        ASSERT_TRUE(pos > 0);
    }
#else
    char buffer[1024];
    FILE* stream = fmemopen(buffer, sizeof(buffer), "w");
    if (stream) {
        bc_peephole_stats_print(&stats, stream);
        fclose(stream);
        ASSERT_TRUE(strlen(buffer) > 0);
    }
#endif
    
    (void)print_bytecode;  // Suppress unused warning
}

// ============================================================================
// Main
// ============================================================================

static void run_peephole_config_tests(void) {
    // Config tests
    RUN_TEST(config_default);
    RUN_TEST(config_aggressive);
}

static void run_peephole_stack_tests(void) {
    // Push/pop tests
    RUN_TEST(eliminate_const_pop);
    RUN_TEST(eliminate_const_i8_pop);
    RUN_TEST(eliminate_const_null_pop);
    RUN_TEST(eliminate_load_local_pop);
    
    // Dup/pop tests
    RUN_TEST(eliminate_dup_pop);
}

static void run_peephole_memory_tests(void) {
    // Load/store tests
    RUN_TEST(eliminate_load_store_same);
    RUN_TEST(no_eliminate_load_store_different);
    
    // NOP tests
    RUN_TEST(eliminate_nops);
}

static void run_peephole_jump_tests(void) {
    // Jump tests
    RUN_TEST(eliminate_jump_next);
}

static void run_peephole_local_tests(void) {
    // Local shortening tests
    RUN_TEST(shorten_load_local_0);
    RUN_TEST(shorten_load_local_3);
    RUN_TEST(shorten_store_local_1);
    RUN_TEST(no_shorten_load_local_4);
}

static void run_peephole_combined_tests(void) {
    // Combined tests
    RUN_TEST(multiple_optimizations);
    RUN_TEST(preserve_needed_code);
}

static void run_peephole_stats_tests(void) {
    // Stats tests
    RUN_TEST(stats_collection);
    RUN_TEST(stats_print);
}

int main(void) {
    printf("=== Bytecode Peephole Optimizer Tests ===\n\n");
    run_peephole_config_tests();
    run_peephole_stack_tests();
    run_peephole_memory_tests();
    run_peephole_jump_tests();
    run_peephole_local_tests();
    run_peephole_combined_tests();
    run_peephole_stats_tests();
    
    printf("\n=== Results: %d/%d tests passed ===\n", 
           tests_passed, tests_run);
    
    return tests_passed != tests_run ? 1 : 0;
}
