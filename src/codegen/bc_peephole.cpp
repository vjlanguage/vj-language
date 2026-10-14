/**
 * VJ Language Bytecode Peephole Optimizer Implementation
 *
 * Local bytecode optimizations to improve runtime performance
 * by simplifying instruction sequences.
 */

#include "vj/bytecode.hpp"
#include <cstdint>
#include "vj/bc_peephole.hpp"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "vj/bc_peephole_impl.hpp"

#define bc_peephole_config_default bc_peephole_config_default_impl
#define bc_peephole_config_aggressive bc_peephole_config_aggressive_impl
#define bc_peephole_optimize bc_peephole_optimize_impl
#define bc_peephole_optimize_module bc_peephole_optimize_module_impl
#define bc_peephole_stats_print bc_peephole_stats_print_impl

namespace vj::codegen {


// ============================================================================
// Configuration
// ============================================================================

BCPeepholeConfig bc_peephole_config_default(void) {
    BCPeepholeConfig cfg{};
    cfg.eliminate_push_pop = true;
    cfg.eliminate_dup_pop = true;
    cfg.fold_constants = true;
    cfg.simplify_jumps = true;
    cfg.eliminate_nops = true;
    cfg.use_short_locals = true;
    cfg.use_short_constants = true;
    cfg.collect_stats = false;
    return cfg;
}

BCPeepholeConfig bc_peephole_config_aggressive(void) {
    BCPeepholeConfig cfg{};
    cfg.eliminate_push_pop = true;
    cfg.eliminate_dup_pop = true;
    cfg.fold_constants = true;
    cfg.simplify_jumps = true;
    cfg.eliminate_nops = true;
    cfg.use_short_locals = true;
    cfg.use_short_constants = true;
    cfg.collect_stats = true;
    return cfg;
}

// ============================================================================
// Instruction Information
// ============================================================================

static int opcode_size(BCOpcode op) {
    switch (op) {
        // Single byte opcodes
        case BC_NOP:
        case BC_HALT:
        case BC_POP:
        case BC_DUP:
        case BC_DUP2:
        case BC_SWAP:
        case BC_ROT:
        case BC_I_ADD:
        case BC_I_SUB:
        case BC_I_MUL:
        case BC_I_DIV:
        case BC_I_MOD:
        case BC_I_NEG:
        case BC_I_INC:
        case BC_I_DEC:
        case BC_F_ADD:
        case BC_F_SUB:
        case BC_F_MUL:
        case BC_F_DIV:
        case BC_F_NEG:
        case BC_BIT_AND:
        case BC_BIT_OR:
        case BC_BIT_XOR:
        case BC_BIT_NOT:
        case BC_SHL:
        case BC_SHR:
        case BC_SAR:
        case BC_CMP_EQ:
        case BC_CMP_NE:
        case BC_CMP_LT:
        case BC_CMP_LE:
        case BC_CMP_GT:
        case BC_CMP_GE:
        case BC_LOG_NOT:
        case BC_LOG_AND:
        case BC_LOG_OR:
        case BC_CONST_NULL:
        case BC_CONST_TRUE:
        case BC_CONST_FALSE:
        case BC_LOAD_LOCAL_0:
        case BC_LOAD_LOCAL_1:
        case BC_LOAD_LOCAL_2:
        case BC_LOAD_LOCAL_3:
        case BC_STORE_LOCAL_0:
        case BC_STORE_LOCAL_1:
        case BC_STORE_LOCAL_2:
        case BC_STORE_LOCAL_3:
        case BC_RETURN:
        case BC_RETURN_VOID:
        case BC_A_NEW:
        case BC_A_LEN:
        case BC_A_GET:
        case BC_A_SET:
        case BC_I32_TO_F64:
        case BC_F64_TO_I32:
            return 1;

        // Two byte opcodes (opcode + 1 byte operand)
        case BC_CONST_I8:
        case BC_LOAD_LOCAL:
        case BC_STORE_LOCAL:
            return 2;

        // Three byte opcodes (opcode + 2 byte operand)
        case BC_CONST:
        case BC_CONST_I16:
        case BC_LOAD_LOCAL_W:
        case BC_STORE_LOCAL_W:
        case BC_LOAD_GLOBAL:
        case BC_STORE_GLOBAL:
        case BC_JUMP:
        case BC_JUMP_IF_TRUE:
        case BC_JUMP_IF_FALSE:
            return 3;

        case BC_CALL:
        case BC_TAIL_CALL:
            return 2;

        case BC_CALL_W:
            return 6;

        // Four byte opcodes
        case BC_CONST_W:
        case BC_CONST_I32:
            return 5;

        default:
            return 1;
    }
}

static bool is_push_opcode(BCOpcode op) {
    switch (op) {
        case BC_CONST:
        case BC_CONST_W:
        case BC_CONST_I8:
        case BC_CONST_I16:
        case BC_CONST_I32:
        case BC_CONST_I64:
        case BC_CONST_F32:
        case BC_CONST_F64:
        case BC_CONST_NULL:
        case BC_CONST_TRUE:
        case BC_CONST_FALSE:
        case BC_LOAD_LOCAL:
        case BC_LOAD_LOCAL_W:
        case BC_LOAD_LOCAL_0:
        case BC_LOAD_LOCAL_1:
        case BC_LOAD_LOCAL_2:
        case BC_LOAD_LOCAL_3:
        case BC_LOAD_GLOBAL:
        case BC_DUP:
            return true;
        default:
            return false;
    }
}

static bool is_load_local(BCOpcode op) {
    return op == BC_LOAD_LOCAL || op == BC_LOAD_LOCAL_W || op == BC_LOAD_LOCAL_0 ||
           op == BC_LOAD_LOCAL_1 || op == BC_LOAD_LOCAL_2 || op == BC_LOAD_LOCAL_3;
}

static bool is_store_local(BCOpcode op) {
    return op == BC_STORE_LOCAL || op == BC_STORE_LOCAL_W || op == BC_STORE_LOCAL_0 ||
           op == BC_STORE_LOCAL_1 || op == BC_STORE_LOCAL_2 || op == BC_STORE_LOCAL_3;
}

static int get_local_slot(const uint8_t* code, size_t pos) {
    BCOpcode const op = (BCOpcode)code[pos];
    switch (op) {
        case BC_LOAD_LOCAL_0:
        case BC_STORE_LOCAL_0:
            return 0;
        case BC_LOAD_LOCAL_1:
        case BC_STORE_LOCAL_1:
            return 1;
        case BC_LOAD_LOCAL_2:
        case BC_STORE_LOCAL_2:
            return 2;
        case BC_LOAD_LOCAL_3:
        case BC_STORE_LOCAL_3:
            return 3;
        case BC_LOAD_LOCAL:
        case BC_STORE_LOCAL:
            return code[pos + 1];
        case BC_LOAD_LOCAL_W:
        case BC_STORE_LOCAL_W:
            return code[pos + 1] | (code[pos + 2] << 8);
        default:
            return -1;
    }
}

// ============================================================================
// Pattern Matching
// ============================================================================

struct PeepholeMatch {
    size_t pos;
    size_t len;
    BCOpcode replacement[4];
    size_t replacement_len;
};

// Check for push X; pop pattern (X pushed then immediately discarded)
static bool match_push_pop(const uint8_t* code, size_t code_size, size_t pos,
                           PeepholeMatch* match) {
    if (pos + 2 > code_size) {
        return false;
    }

    BCOpcode const op1 = (BCOpcode)code[pos];
    if (!is_push_opcode(op1)) {
        return false;
    }

    int const size1 = opcode_size(op1);
    if (pos + size1 >= code_size) {
        return false;
    }

    BCOpcode const op2 = (BCOpcode)code[pos + size1];
    if (op2 != BC_POP) {
        return false;
    }

    // Don't remove loads with side effects or needed for stack effects
    if (op1 == BC_DUP) {
        return false;  // DUP before POP is OK to remove
    }

    match->pos = pos;
    match->len = size1 + 1;
    match->replacement_len = 0;  // Remove entirely
    return true;
}

// Check for dup; pop pattern
static bool match_dup_pop(const uint8_t* code, size_t code_size, size_t pos, PeepholeMatch* match) {
    if (pos + 2 > code_size) {
        return false;
    }

    if (code[pos] != BC_DUP) {
        return false;
    }
    if (code[pos + 1] != BC_POP) {
        return false;
    }

    match->pos = pos;
    match->len = 2;
    match->replacement_len = 0;
    return true;
}

// Check for load N; store N (useless copy)
static bool match_load_store_same(const uint8_t* code, size_t code_size, size_t pos,
                                  PeepholeMatch* match) {
    if (pos + 2 > code_size) {
        return false;
    }

    BCOpcode const op1 = (BCOpcode)code[pos];
    if (!is_load_local(op1)) {
        return false;
    }

    int const size1 = opcode_size(op1);
    if (pos + size1 >= code_size) {
        return false;
    }

    BCOpcode const op2 = (BCOpcode)code[pos + size1];
    if (!is_store_local(op2)) {
        return false;
    }

    int const slot1 = get_local_slot(code, pos);
    int const slot2 = get_local_slot(code, pos + size1);

    if (slot1 != slot2 || slot1 < 0) {
        return false;
    }

    int const size2 = opcode_size(op2);

    match->pos = pos;
    match->len = size1 + size2;
    match->replacement_len = 0;
    return true;
}

// Check for jump to next instruction
static bool match_jump_next(const uint8_t* code, size_t code_size, size_t pos,
                            PeepholeMatch* match) {
    if (pos + 3 > code_size) {
        return false;
    }

    BCOpcode const op = (BCOpcode)code[pos];
    if (op != BC_JUMP) {
        return false;
    }

    int16_t const offset = (int16_t)(code[pos + 1] | (code[pos + 2] << 8));

    // Jump offset of 0 means jump to next instruction
    if (offset == 0) {
        match->pos = pos;
        match->len = 3;
        match->replacement_len = 0;
        return true;
    }

    return false;
}

// Convert LOAD_LOCAL N to LOAD_LOCAL_N for small N
static bool match_shorten_local(const uint8_t* code, size_t code_size, size_t pos,
                                PeepholeMatch* match) {
    if (pos + 2 > code_size) {
        return false;
    }

    BCOpcode const op = (BCOpcode)code[pos];
    uint8_t const slot = code[pos + 1];

    if (op == BC_LOAD_LOCAL && slot <= 3) {
        match->pos = pos;
        match->len = 2;
        match->replacement[0] = (BCOpcode)(BC_LOAD_LOCAL_0 + slot);
        match->replacement_len = 1;
        return true;
    }

    if (op == BC_STORE_LOCAL && slot <= 3) {
        match->pos = pos;
        match->len = 2;
        match->replacement[0] = (BCOpcode)(BC_STORE_LOCAL_0 + slot);
        match->replacement_len = 1;
        return true;
    }

    return false;
}

// ============================================================================
// Optimization Application
// ============================================================================

static void apply_match(uint8_t* code, size_t* code_size, const PeepholeMatch* match) {
    size_t const old_len = match->len;
    size_t const new_len = match->replacement_len;

    // Copy replacement opcodes
    for (size_t i = 0; i < new_len; i++) {
        code[match->pos + i] = match->replacement[i];
    }

    // Shift remaining code if size changed
    if (new_len < old_len) {
        size_t const shift = old_len - new_len;
        memmove(code + match->pos + new_len, code + match->pos + old_len,
                *code_size - match->pos - old_len);
        *code_size -= shift;
    } else if (new_len > old_len) {
        // Expansion not supported in this simple implementation
    }
}

// ============================================================================
// Main Optimization Pass
// ============================================================================

bool bc_peephole_optimize(uint8_t* code, size_t* code_size, const BCPeepholeConfig* config,
                          BCPeepholeStats* stats) {
    if (!code || !code_size || *code_size == 0) {
        return false;
    }

    BCPeepholeConfig const default_config = bc_peephole_config_default();
    if (!config) {
        config = &default_config;
    }

    BCPeepholeStats local_stats{};
    if (!stats) {
        stats = &local_stats;
    }

    bool changed = true;
    bool any_changed = false;

    while (changed) {
        changed = false;
        stats->passes_run++;

        for (size_t pos = 0; pos < *code_size;) {
            PeepholeMatch match{};
            bool matched = false;

            // Try each pattern
            if (config->eliminate_push_pop && match_push_pop(code, *code_size, pos, &match)) { // NOLINT(bugprone-branch-clone): preserve match priority
                matched = true;
                stats->push_pop_eliminated++;
            } else if (config->eliminate_dup_pop && match_dup_pop(code, *code_size, pos, &match)) {
                matched = true;
                stats->dup_pop_eliminated++;
            } else if (config->eliminate_push_pop && // NOLINT(bugprone-branch-clone): preserve match priority
                       match_load_store_same(code, *code_size, pos, &match)) {
                matched = true;
                stats->push_pop_eliminated++;
            } else if (config->simplify_jumps && match_jump_next(code, *code_size, pos, &match)) {
                matched = true;
                stats->jumps_simplified++;
            } else if (config->use_short_locals &&
                       match_shorten_local(code, *code_size, pos, &match)) {
                matched = true;
                stats->locals_shortened++;
            }

            if (matched) {
                apply_match(code, code_size, &match);
                stats->total_instructions_removed += match.len - match.replacement_len;
                changed = true;
                any_changed = true;
                // Don't advance pos - check this position again
            } else {
                // Advance to next instruction
                BCOpcode const op = (BCOpcode)code[pos];
                pos += opcode_size(op);
            }
        }
    }

    // Remove NOPs in a final pass
    if (config->eliminate_nops) {
        size_t write_pos = 0;
        for (size_t read_pos = 0; read_pos < *code_size;) {
            BCOpcode const op = (BCOpcode)code[read_pos];
            int const size = opcode_size(op);

            if (op == BC_NOP) {
                stats->nops_eliminated++;
                read_pos++;
                any_changed = true;
            } else {
                if (write_pos != read_pos) {
                    memmove(code + write_pos, code + read_pos, size);
                }
                write_pos += size;
                read_pos += size;
            }
        }
        *code_size = write_pos;
    }

    return any_changed;
}

// ============================================================================
// Module Optimization
// ============================================================================

size_t bc_peephole_optimize_module(BCModule* module, const BCPeepholeConfig* config,
                                   BCPeepholeStats* stats) {
    if (!module || module->code_size == 0) {
        return 0;
    }

    BCPeepholeStats local_stats{};
    if (!stats) {
        stats = &local_stats;
    }

    size_t const original_size = module->code_size;

    // Optimize the entire code section
    // Note: A more sophisticated implementation would process each function separately
    // to maintain correct jump offsets
    bc_peephole_optimize(module->code, &module->code_size, config, stats);

    return original_size - module->code_size;
}

// ============================================================================
// Statistics Printing
// ============================================================================

void bc_peephole_stats_print(const BCPeepholeStats* stats, FILE* out) {
    if (!stats || !out) {
        return;
    }

    fprintf(out, "Bytecode Peephole Optimization Statistics:\n");
    fprintf(out, "  Push/pop pairs eliminated: %zu\n", stats->push_pop_eliminated);
    fprintf(out, "  Dup/pop pairs eliminated:  %zu\n", stats->dup_pop_eliminated);
    fprintf(out, "  Constants folded:          %zu\n", stats->constants_folded);
    fprintf(out, "  Jumps simplified:          %zu\n", stats->jumps_simplified);
    fprintf(out, "  NOPs eliminated:           %zu\n", stats->nops_eliminated);
    fprintf(out, "  Locals shortened:          %zu\n", stats->locals_shortened);
    fprintf(out, "  Constants shortened:       %zu\n", stats->constants_shortened);
    fprintf(out, "  Total bytes removed:       %zu\n", stats->total_instructions_removed);
    fprintf(out, "  Optimization passes:       %zu\n", stats->passes_run);
}

} // namespace vj::codegen
