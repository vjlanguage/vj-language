#include <doctest/doctest.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
#include "vj/bc_peephole.hpp"
#include "vj/bytecode.hpp"
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE("config_default") {
    BCPeepholeConfig const config = bc_peephole_config_default();

    REQUIRE(config.eliminate_push_pop);
    REQUIRE(config.eliminate_dup_pop);
    REQUIRE(config.fold_constants);
    REQUIRE(config.simplify_jumps);
    REQUIRE(config.eliminate_nops);
    REQUIRE(config.use_short_locals);
    REQUIRE_FALSE(config.collect_stats);
}

TEST_CASE("config_aggressive") {
    BCPeepholeConfig const config = bc_peephole_config_aggressive();

    REQUIRE(config.collect_stats);
}

// ============================================================================
// Push/Pop Elimination Tests
// ============================================================================

TEST_CASE("eliminate_const_pop") {
    // CONST idx16; POP -> (nothing)
    uint8_t code[] = { BC_CONST, 0, 0, BC_POP };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    BCPeepholeConfig const config = bc_peephole_config_default();

    bool const changed = bc_peephole_optimize(code, &size, &config, &stats);

    REQUIRE(changed);
    REQUIRE((size) == (0));
    REQUIRE((stats.push_pop_eliminated) == (1));
}

TEST_CASE("eliminate_const_i8_pop") {
    // CONST_I8 val; POP -> (nothing)
    uint8_t code[] = { BC_CONST_I8, 42, BC_POP };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE(changed);
    REQUIRE((size) == (0));
}

TEST_CASE("eliminate_const_null_pop") {
    // CONST_NULL; POP -> (nothing)
    uint8_t code[] = { BC_CONST_NULL, BC_POP };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE(changed);
    REQUIRE((size) == (0));
}

TEST_CASE("eliminate_load_local_pop") {
    // LOAD_LOCAL idx; POP -> (nothing)
    uint8_t code[] = { BC_LOAD_LOCAL, 0, BC_POP };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE(changed);
    REQUIRE((size) == (0));
}

// ============================================================================
// Dup/Pop Elimination Tests
// ============================================================================

TEST_CASE("eliminate_dup_pop") {
    // DUP; POP -> (nothing)
    uint8_t code[] = { BC_DUP, BC_POP };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    REQUIRE(changed);
    REQUIRE((size) == (0));
    REQUIRE((stats.dup_pop_eliminated) == (1));
}

// ============================================================================
// Load/Store Same Elimination Tests
// ============================================================================

TEST_CASE("eliminate_load_store_same") {
    // LOAD_LOCAL 0; STORE_LOCAL 0 -> (nothing)
    uint8_t code[] = { BC_LOAD_LOCAL, 0, BC_STORE_LOCAL, 0 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE(changed);
    REQUIRE((size) == (0));
}

TEST_CASE("no_eliminate_load_store_different") {
    // LOAD_LOCAL 0; STORE_LOCAL 1 -> keep (copy operation)
    uint8_t code[] = { BC_LOAD_LOCAL, 0, BC_STORE_LOCAL, 1 };
    size_t const original_size = sizeof(code);
    size_t size = original_size;
    
    // Unused for now, may be optimized for local shortening
    (void)bc_peephole_optimize(code, &size, nullptr, nullptr);
    
    // Size may have changed due to local shortening, but shouldn't grow
    REQUIRE(size <= original_size);
}

// ============================================================================
// NOP Elimination Tests
// ============================================================================

TEST_CASE("eliminate_nops") {
    uint8_t code[] = { BC_NOP, BC_NOP, BC_NOP, BC_I_ADD };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    REQUIRE(changed);
    REQUIRE(stats.nops_eliminated >= 3);
    REQUIRE((size) == (1));  // Just the ADD
    REQUIRE((code[0]) == (BC_I_ADD));
}

// ============================================================================
// Jump Simplification Tests
// ============================================================================

TEST_CASE("eliminate_jump_next") {
    // JUMP +0 (offset=0, next instruction) -> nothing
    // Jump offset is relative to instruction after the jump
    uint8_t code[] = { BC_JUMP, 0, 0, BC_I_ADD };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    REQUIRE(changed);
    REQUIRE(stats.jumps_simplified >= 1);
}

// ============================================================================
// Local Shortening Tests
// ============================================================================

TEST_CASE("shorten_load_local_0") {
    // LOAD_LOCAL 0 -> LOAD_LOCAL_0
    uint8_t code[] = { BC_LOAD_LOCAL, 0 };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    REQUIRE(changed);
    REQUIRE((size) == (1));
    REQUIRE((code[0]) == (BC_LOAD_LOCAL_0));
    REQUIRE((stats.locals_shortened) == (1));
}

TEST_CASE("shorten_load_local_3") {
    // LOAD_LOCAL 3 -> LOAD_LOCAL_3
    uint8_t code[] = { BC_LOAD_LOCAL, 3 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE(changed);
    REQUIRE((size) == (1));
    REQUIRE((code[0]) == (BC_LOAD_LOCAL_3));
}

TEST_CASE("shorten_store_local_1") {
    // STORE_LOCAL 1 -> STORE_LOCAL_1
    uint8_t code[] = { BC_STORE_LOCAL, 1 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE(changed);
    REQUIRE((size) == (1));
    REQUIRE((code[0]) == (BC_STORE_LOCAL_1));
}

TEST_CASE("no_shorten_load_local_4") {
    // LOAD_LOCAL 4 -> keep (no short form for slot 4)
    uint8_t code[] = { BC_LOAD_LOCAL, 4 };
    size_t size = sizeof(code);

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE_FALSE(changed);
    REQUIRE((size) == (2));
}

// ============================================================================
// Combined Pattern Tests
// ============================================================================

TEST_CASE("multiple_optimizations") {
    // NOP; LOAD_LOCAL 0; POP; NOP -> (nothing)
    uint8_t code[] = { BC_NOP, BC_LOAD_LOCAL, 0, BC_POP, BC_NOP };
    size_t size = sizeof(code);
    
    BCPeepholeStats stats = {};
    bool const changed = bc_peephole_optimize(code, &size, nullptr, &stats);

    REQUIRE(changed);
    REQUIRE((size) == (0));
}

TEST_CASE("preserve_needed_code") {
    // ADD; SUB -> keep (needed operations)
    uint8_t code[] = { BC_I_ADD, BC_I_SUB };
    size_t const original_size = sizeof(code);
    size_t size = original_size;

    bool const changed = bc_peephole_optimize(code, &size, nullptr, nullptr);

    REQUIRE_FALSE(changed);
    REQUIRE((size) == (original_size));
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("stats_collection") {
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
    
    REQUIRE(stats.nops_eliminated >= 1);
    REQUIRE(stats.dup_pop_eliminated >= 1);
    REQUIRE(stats.push_pop_eliminated >= 1);
    REQUIRE(stats.passes_run >= 1);
}

TEST_CASE("stats_print") {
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
        REQUIRE(pos > 0);
    }
#else
    char buffer[1024];
    FILE* stream = fmemopen(buffer, sizeof(buffer), "w");
    if (stream) {
        bc_peephole_stats_print(&stats, stream);
        fclose(stream);
        REQUIRE(strlen(buffer) > 0);
    }
#endif
    
}

