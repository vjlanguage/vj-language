/**
 * @file bytecode_verify.cpp
 * @brief VJ Language Bytecode Verification
 * 
 * Verifies bytecode modules for:
 * - Structural integrity
 * - Type safety
 * - Stack balance
 * - Control flow validity
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/bytecode.hpp"
#include "vj/bytecode_verify_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <limits>
#define bc_verify bc_verify_impl
#define bc_verify_detailed bc_verify_detailed_impl
#define bc_verify_result_free bc_verify_result_free_impl

namespace vj::codegen {


// ============================================================================
// Verification Context
// ============================================================================

#define MAX_VERIFY_ERRORS 100
#define MAX_STACK_STATES 1024

struct BCVerifyError {
    char message[256];
    uint32_t offset;
    const char* category;
};

struct BCVerifyContext {
    BCVerifyError errors[MAX_VERIFY_ERRORS];
    size_t error_count;
    
    // Stack tracking for current function
    int16_t* stack_states;      // Stack depth at each PC
    size_t stack_states_cap;
    
    // Current function info
    uint32_t func_idx;
    uint32_t code_start;
    uint32_t code_end;
    uint16_t max_stack;
    uint16_t max_locals;
    
    // Module reference
    const BCModule* module;
};

// ============================================================================
// Error Reporting
// ============================================================================

// NOLINTNEXTLINE(cert-dcl50-cpp): internal printf-style diagnostic formatter
static void verify_error(BCVerifyContext* ctx, uint32_t offset,
                         const char* category, const char* format, ...) {
    if (ctx->error_count >= MAX_VERIFY_ERRORS) return;
    
    BCVerifyError* err = &ctx->errors[ctx->error_count++];
    err->offset = offset;
    err->category = category;
    
    va_list args;
    va_start(args, format);
    vsnprintf(err->message, sizeof(err->message), format, args);
    va_end(args);
}

// ============================================================================
// Header Verification
// ============================================================================

static bool verify_header(BCVerifyContext* ctx) {
    const BCModule* mod = ctx->module;
    bool valid = true;
    
    if (mod->header.magic != BC_MAGIC) {
        verify_error(ctx, 0, "header", "Invalid magic number: 0x%08X", 
                    mod->header.magic);
        valid = false;
    }
    
    if (mod->header.version_major > BC_VERSION_MAJOR) {
        verify_error(ctx, 0, "header", 
                    "Unsupported version: %d.%d.%d (max: %d.%d.%d)",
                    mod->header.version_major, mod->header.version_minor,
                    mod->header.version_patch,
                    BC_VERSION_MAJOR, BC_VERSION_MINOR, BC_VERSION_PATCH);
        valid = false;
    }
    
    return valid;
}

// ============================================================================
// Constant Pool Verification
// ============================================================================

static bool verify_constant_pool(BCVerifyContext* ctx) {
    const BCModule* mod = ctx->module;
    bool valid = true;
    
    if (mod->const_pool.count > BC_MAX_CONSTANTS) {
        verify_error(ctx, 0, "constants", "Too many constants: %zu (max: %d)",
                    mod->const_pool.count, BC_MAX_CONSTANTS);
        valid = false;
    }
    
    for (size_t i = 0; i < mod->const_pool.count; i++) {
        const BCConstant* c = &mod->const_pool.entries[i];
        
        // Verify type tag is valid
        if (c->type > BC_TYPE_NOMINAL_OBJECT) {
            verify_error(ctx, (uint32_t)i, "constants", 
                        "Invalid constant type tag: %d at index %zu", c->type, i);
            valid = false;
            continue;
        }
        
        // Verify string constants
        if (c->type == BC_TYPE_STRING) {
            uint32_t const offset = c->value.string.offset;
            uint32_t const length = c->value.string.length;

            if (offset + length > mod->const_pool.string_size) {
                verify_error(ctx, (uint32_t)i, "constants",
                            "String constant %zu out of bounds: offset=%u, len=%u, table_size=%zu",
                            i, offset, length, mod->const_pool.string_size);
                valid = false;
            }
        }
    }
    
    return valid;
}

// ============================================================================
// Function Table Verification
// ============================================================================

static bool verify_function_table(BCVerifyContext* ctx) {
    const BCModule* mod = ctx->module;
    bool valid = true;
    
    if (mod->func_table.count > BC_MAX_FUNCTIONS) {
        verify_error(ctx, 0, "functions", "Too many functions: %zu (max: %d)",
                    mod->func_table.count, BC_MAX_FUNCTIONS);
        valid = false;
    }
    
    for (size_t i = 0; i < mod->func_table.count; i++) {
        const BCFuncDef* f = &mod->func_table.functions[i];
        
        // Verify name index
        if (f->name_idx >= mod->const_pool.count) {
            verify_error(ctx, (uint32_t)i, "functions",
                        "Function %zu has invalid name index: %u (max: %zu)",
                        i, f->name_idx, mod->const_pool.count);
            valid = false;
        } else {
            const BCConstant* name_const = &mod->const_pool.entries[f->name_idx];
            if (name_const->type != BC_TYPE_STRING) {
                verify_error(ctx, (uint32_t)i, "functions",
                            "Function %zu name constant is not a string (type=%d)",
                            i, name_const->type);
                valid = false;
            }
        }
        
        // Verify code range
        if (f->code_offset + f->code_size > mod->code_size) {
            verify_error(ctx, (uint32_t)i, "functions",
                        "Function %zu code out of bounds: offset=%u, size=%u, code_size=%zu",
                        i, f->code_offset, f->code_size, mod->code_size);
            valid = false;
        }
        
        // Verify stack limits
        if (f->max_stack > BC_MAX_STACK) {
            verify_error(ctx, (uint32_t)i, "functions",
                        "Function %zu max_stack too large: %u (max: %d)",
                        i, f->max_stack, BC_MAX_STACK);
            valid = false;
        }
        
        if (f->max_locals > BC_MAX_LOCALS) {
            verify_error(ctx, (uint32_t)i, "functions",
                        "Function %zu max_locals too large: %u (max: %d)",
                        i, f->max_locals, BC_MAX_LOCALS);
            valid = false;
        }
    }
    
    return valid;
}

// ============================================================================
// Instruction Verification
// ============================================================================

static bool verify_operand(BCVerifyContext* ctx, uint32_t pc, 
                           BCOpcode op, int operand_idx __attribute__((unused))) {
    const BCModule* mod = ctx->module;
    const uint8_t* code = mod->code;
    int const operand_size = bc_opcode_operand_size(op);

    // Check operand is within bounds
    if (pc + 1 + operand_size > ctx->code_end) {
        verify_error(ctx, pc, "instruction",
                    "Instruction at %u truncated: opcode %s needs %d operand bytes",
                    pc, bc_opcode_name(op), operand_size);
        return false;
    }
    
    // Specific operand validation
    switch (op) {
        case BC_LOAD_LOCAL:
        case BC_STORE_LOCAL: {
            uint8_t const slot = code[pc + 1];
            if (slot >= ctx->max_locals) {
                verify_error(ctx, pc, "instruction",
                            "Local slot %d out of range (max_locals=%d)",
                            slot, ctx->max_locals);
                return false;
            }
            break;
        }
        
        case BC_LOAD_LOCAL_W:
        case BC_STORE_LOCAL_W: {
            uint16_t const slot = code[pc + 1] | ((uint16_t)code[pc + 2] << 8);
            if (slot >= ctx->max_locals) {
                verify_error(ctx, pc, "instruction",
                            "Local slot %d out of range (max_locals=%d)",
                            slot, ctx->max_locals);
                return false;
            }
            break;
        }
        
        case BC_CONST: {
            uint16_t const idx = code[pc + 1] | ((uint16_t)code[pc + 2] << 8);
            if (idx >= mod->const_pool.count) {
                verify_error(ctx, pc, "instruction",
                            "Constant index %d out of range (count=%zu)",
                            idx, mod->const_pool.count);
                return false;
            }
            if (mod->const_pool.entries[idx].type == BC_TYPE_NOMINAL_OBJECT) {
                verify_error(ctx, pc, "instruction",
                             "Nominal object references cannot be loaded as values");
                return false;
            }
            break;
        }
        
        case BC_CONST_W: {
            uint32_t const idx = code[pc + 1] | ((uint32_t)code[pc + 2] << 8) |
                                 ((uint32_t)code[pc + 3] << 16) | ((uint32_t)code[pc + 4] << 24);
            if (idx >= mod->const_pool.count) {
                verify_error(ctx, pc, "instruction",
                            "Constant index %d out of range (count=%zu)",
                            idx, mod->const_pool.count);
                return false;
            }
            if (mod->const_pool.entries[idx].type == BC_TYPE_NOMINAL_OBJECT) {
                verify_error(ctx, pc, "instruction",
                             "Nominal object references cannot be loaded as values");
                return false;
            }
            break;
        }

        case BC_O_NEW: {
            const uint16_t index = code[pc + 1] |
                (static_cast<uint16_t>(code[pc + 2]) << 8);
            if (index >= mod->const_pool.count) {
                verify_error(ctx, pc, "instruction",
                             "Nominal object type reference %u out of range", index);
                return false;
            }
            const BCConstant& operand = mod->const_pool.entries[index];
            const uint32_t schema_index = operand.type == BC_TYPE_NOMINAL_OBJECT
                ? operand.value.nominal_object.schema_idx : index;
            if (schema_index >= mod->const_pool.count) {
                verify_error(ctx, pc, "instruction", "Nominal object schema out of range");
                return false;
            }
            const BCConstant& constant = mod->const_pool.entries[schema_index];
            constexpr char prefix[] = "type:10:struct_";
            if (constant.type != BC_TYPE_STRING ||
                constant.value.string.offset > mod->const_pool.string_size ||
                constant.value.string.length >
                    mod->const_pool.string_size - constant.value.string.offset ||
                constant.value.string.length < sizeof(prefix) - 1 ||
                !mod->const_pool.string_data ||
                std::memcmp(mod->const_pool.string_data + constant.value.string.offset,
                            prefix, sizeof(prefix) - 1) != 0) {
                verify_error(ctx, pc, "instruction",
                             "Nominal object operand must reference a struct descriptor");
                return false;
            }
            break;
        }

        case BC_A_PUSH_DB_ROW: {
            uint16_t const type_index = code[pc + 1] |
                ((uint16_t)code[pc + 2] << 8);
            uint16_t const spec_index = code[pc + 3] |
                ((uint16_t)code[pc + 4] << 8);
            if (type_index >= mod->const_pool.count ||
                spec_index >= mod->const_pool.count) {
                verify_error(ctx, pc, "instruction",
                             "DB row constant index out of range (type=%u, spec=%u, count=%zu)",
                             type_index, spec_index, mod->const_pool.count);
                return false;
            }
            if (mod->const_pool.entries[type_index].type != BC_TYPE_NOMINAL_OBJECT ||
                mod->const_pool.entries[spec_index].type != BC_TYPE_STRING) {
                verify_error(ctx, pc, "instruction",
                             "DB row operands must reference a nominal type and field specification");
                return false;
            }
            break;
        }
        
        case BC_JUMP:
        case BC_JUMP_IF_TRUE:
        case BC_JUMP_IF_FALSE:
        case BC_JUMP_IF_NULL:
        case BC_JUMP_IF_NOT_NULL: {
            int16_t const offset = (int16_t)(code[pc + 1] | ((uint16_t)code[pc + 2] << 8));
            int32_t const target = (int32_t)(pc + 3) + offset;  // Relative to end of instruction

            if (target < (int32_t)ctx->code_start || target >= (int32_t)ctx->code_end) {
                verify_error(ctx, pc, "instruction",
                            "Jump target %d out of function bounds [%u, %u)",
                            target, ctx->code_start, ctx->code_end);
                return false;
            }
            break;
        }
        
        case BC_CALL:
        case BC_TAIL_CALL: {
            uint8_t const argc = code[pc + 1];

            if (argc > 255) {
                verify_error(ctx, pc, "instruction",
                            "Too many call arguments: %d", argc);
                return false;
            }
            break;
        }

        case BC_CALL_W: {
            uint32_t const func_idx = code[pc + 1] | ((uint32_t)code[pc + 2] << 8) |
                                      ((uint32_t)code[pc + 3] << 16) |
                                      ((uint32_t)code[pc + 4] << 24);
            if (func_idx >= mod->func_table.count) {
                verify_error(ctx, pc, "instruction",
                             "Direct call target %u out of range (count=%zu)",
                             func_idx, mod->func_table.count);
                return false;
            }
            break;
        }

        case BC_CALL_LINKED: {
            const uint32_t name_index = code[pc + 1] |
                ((uint32_t)code[pc + 2] << 8) |
                ((uint32_t)code[pc + 3] << 16) |
                ((uint32_t)code[pc + 4] << 24);
            if (name_index >= mod->const_pool.count) {
                verify_error(ctx, pc, "instruction",
                             "Linked call name constant %u out of range (count=%zu)",
                             name_index, mod->const_pool.count);
                return false;
            }
            break;
        }

        case BC_CALL_NATIVE: {
            uint16_t const func_idx = code[pc + 1] | ((uint16_t)code[pc + 2] << 8);
            uint8_t const argc = code[pc + 3];

            if (func_idx >= mod->func_table.count && 
                func_idx >= mod->const_pool.count) {
                verify_error(ctx, pc, "instruction",
                            "Call target %d invalid (funcs=%zu, consts=%zu)",
                            func_idx, mod->func_table.count, mod->const_pool.count);
                return false;
            }
            
            if (argc > 255) {
                verify_error(ctx, pc, "instruction",
                            "Too many call arguments: %d", argc);
                return false;
            }
            break;
        }

        case BC_CALL_INTERFACE: {
            uint8_t const argc = code[pc + 5];
            if (argc > 255) {
                verify_error(ctx, pc, "instruction",
                            "Too many interface call arguments: %d", argc);
                return false;
            }
            break;
        }

        case BC_INTERFACE_WRAP: {
            uint8_t const method_count = code[pc + 3];
            if (method_count > 255) {
                verify_error(ctx, pc, "instruction",
                             "Too many interface methods: %d", method_count);
                return false;
            }
            break;
        }
        
        default:
            break;
    }
    
    return true;
}

// ============================================================================
// Stack Balance Verification
// ============================================================================

static bool verify_stack_balance(BCVerifyContext* ctx, const BCFuncDef* func) { // NOLINT(readability-function-size): stack dataflow validation is one bounded control-flow pass.
    const BCModule* mod = ctx->module;
    const uint8_t* code = mod->code;
    
    // Initialize stack states to -2 (unvisited)
    size_t const code_len = func->code_size;
    if (code_len > ctx->stack_states_cap) {
        vj_heap_free(ctx->stack_states);
        ctx->stack_states = static_cast<decltype(ctx->stack_states)>(vj_heap_alloc(code_len * sizeof(int16_t)));
        if (!ctx->stack_states) return false;
        ctx->stack_states_cap = code_len;
    }
    
    for (size_t i = 0; i < code_len; i++) {
        ctx->stack_states[i] = -2;  // Unvisited
    }
    
    // Worklist-based verification
    struct WorkItem {
        uint32_t pc;
        int16_t stack_depth;
    };
    WorkItem* worklist = static_cast<WorkItem*>(vj_heap_alloc(code_len * sizeof(WorkItem)));
    if (!worklist) return false;
    
    size_t worklist_count = 0;
    
    // Start at function entry with stack depth 0
    worklist[worklist_count++] = WorkItem{0, 0};
    
    bool valid = true;
    
    while (worklist_count > 0 && valid) {
        WorkItem const item = worklist[--worklist_count];
        uint32_t pc = item.pc;
        int16_t stack_depth = item.stack_depth;
        
        // Process instructions until terminator or visited
        while (pc < code_len) {
            // Check if already visited with different stack depth
            if (ctx->stack_states[pc] != -2) {
                if (ctx->stack_states[pc] != stack_depth) {
                    verify_error(ctx, func->code_offset + pc, "stack",
                                "Stack depth mismatch at PC %u: expected %d, got %d",
                                pc, ctx->stack_states[pc], stack_depth);
                    valid = false;
                }
                break;
            }
            
            ctx->stack_states[pc] = stack_depth;

            BCOpcode const op = (BCOpcode)code[func->code_offset + pc];
            int effect = bc_opcode_stack_effect(op);
            int const operand_size = bc_opcode_operand_size(op);

            const int required_sequence_operands =
                (op == BC_A_PUSH || op == BC_A_PUSH_DB_ROW) ? 2
                : op == BC_S_CONCAT_PARTS ? 1 : 0;
            if (stack_depth < required_sequence_operands) {
                verify_error(ctx, func->code_offset + pc, "stack",
                             "Missing operands for %s: need %d, have %d",
                             bc_opcode_name(op), required_sequence_operands, stack_depth);
                valid = false;
                break;
            }

            // Handle variable stack effects
            if (effect == -128) {
                // Variable effect - depends on operand
                switch (op) {
                    case BC_CALL:
                    case BC_TAIL_CALL: {
                        uint8_t const argc = code[func->code_offset + pc + 1];
                        effect = 1 - argc - 1;  // Pop callee + args, push result
                        break;
                    }
                    case BC_CALL_W: {
                        uint8_t const argc = code[func->code_offset + pc + 5];
                        effect = 1 - argc;
                        break;
                    }
                    case BC_INTERFACE_WRAP: {
                        uint8_t const method_count = code[func->code_offset + pc + 3];
                        effect = -((int)method_count + 1) + 1;
                        break;
                    }
                    case BC_CALL_NATIVE: {
                        uint8_t const argc = code[func->code_offset + pc + 3];
                        effect = 1 - argc;  // Pop args, push result
                        break;
                    }
                    case BC_CLOSURE_NEW: {
                        uint8_t const caps = code[func->code_offset + pc + 3];
                        effect = 1 - caps;  // Pop captures, push closure
                        break;
                    }
                    case BC_VARIANT_NEW: {
                        uint8_t const has_payload = code[func->code_offset + pc + 1];
                        effect = has_payload ? -1 : 0;
                        break;
                    }
                    case BC_CLOSURE_CALL: {
                        uint8_t const argc = code[func->code_offset + pc + 1];
                        effect = 1 - argc - 1;  // Pop closure + args, push result
                        break;
                    }
                    default:
                        effect = 0;
                        break;
                }
            }
            
            // Update stack depth only after proving the narrow worklist field can represent it.
            int32_t const next_stack_depth = static_cast<int32_t>(stack_depth) + effect;
            if (next_stack_depth < std::numeric_limits<int16_t>::min() ||
                next_stack_depth > std::numeric_limits<int16_t>::max()) {
                verify_error(ctx, func->code_offset + pc, "stack",
                             "Stack depth out of range at PC %u", pc);
                valid = false;
                break;
            }
            stack_depth = static_cast<int16_t>(next_stack_depth);
            
            if (stack_depth < 0) {
                verify_error(ctx, func->code_offset + pc, "stack",
                            "Stack underflow at PC %u (depth=%d after %s)",
                            pc, stack_depth, bc_opcode_name(op));
                valid = false;
                break;
            }
            
            if (stack_depth > (int16_t)func->max_stack) {
                verify_error(ctx, func->code_offset + pc, "stack",
                            "Stack overflow at PC %u (depth=%d, max=%d)",
                            pc, stack_depth, func->max_stack);
                valid = false;
                break;
            }
            
            // Handle control flow
            const BCInstructionInfo* info = bc_get_instruction_info(op);
            
            // Check return instruction BEFORE applying stack effect
            if (info->flags & BC_INST_FLAG_RETURN) {
                // Return - verify stack has correct depth BEFORE consuming value
                // stack_depth is the depth AFTER applying the instruction effect
                // So for BC_RETURN (effect -1), if stack_depth is 0, it means
                // there was 1 value before (which is correct)
                if (op == BC_RETURN) {
                    // The return pops 1 value, so prior depth should be 1
                    // After effect: stack_depth = prior_depth + (-1)
                    // So prior_depth = stack_depth + 1
                    // We want prior_depth == 1, i.e., stack_depth should be 0 after effect
                    if (stack_depth != 0) {
                        verify_error(ctx, func->code_offset + pc, "stack",
                                    "Return with incorrect stack depth: %d (expected 0 after pop)",
                                    stack_depth);
                        valid = false;
                    }
                } else if (op == BC_RETURN_VOID) {
                    if (stack_depth != 0) {
                        verify_error(ctx, func->code_offset + pc, "stack",
                                    "Return void with non-empty stack: %d",
                                    stack_depth);
                        valid = false;
                    }
                }
                break;
            }
            
            if (info->flags & BC_INST_FLAG_BRANCH) {
                // Calculate branch target
                int16_t const offset = (int16_t)(code[func->code_offset + pc + 1] |
                                                 ((uint16_t)code[func->code_offset + pc + 2] << 8));
                uint32_t const target = pc + 3 + offset;

                if (target < code_len) {
                    // Add branch target to worklist
                    int16_t const target_depth = stack_depth;

                    // Conditional branches pop the condition
                    if (op != BC_JUMP && op != BC_JUMP_W) {
                        // Condition was already popped in effect
                    }
                    
                    if (ctx->stack_states[target] == -2) {
                        worklist[worklist_count++] = WorkItem{target, target_depth};
                    } else if (ctx->stack_states[target] != target_depth) {
                        verify_error(ctx, func->code_offset + target, "stack",
                                    "Branch target stack mismatch at PC %u",
                                    target);
                        valid = false;
                    }
                }
                
                // Unconditional jump ends this path
                if (op == BC_JUMP || op == BC_JUMP_W) {
                    break;
                }
            }
            
            // BC_CLOSURE_NEW has variable-length encoding: the fixed 3 operand
            // bytes are followed by capture_count per-capture flag bytes.
            if (op == BC_CLOSURE_NEW) {
                uint8_t const caps = code[func->code_offset + pc + 3];
                pc += 1 + 3 + caps;
            } else {
                pc += 1 + operand_size;
            }
        }
    }
    
    vj_heap_free(worklist);
    return valid;
}

// ============================================================================
// Function Verification
// ============================================================================

static bool verify_function(BCVerifyContext* ctx, uint32_t func_idx) {
    const BCModule* mod = ctx->module;
    const BCFuncDef* func = &mod->func_table.functions[func_idx];
    
    ctx->func_idx = func_idx;
    ctx->code_start = func->code_offset;
    ctx->code_end = func->code_offset + func->code_size;
    ctx->max_stack = func->max_stack;
    ctx->max_locals = func->max_locals;
    
    bool valid = true;
    
    // Verify each instruction
    uint32_t pc = func->code_offset;
    while (pc < ctx->code_end) {
        BCOpcode const op = (BCOpcode)mod->code[pc];

        // Validate opcode
        const BCInstructionInfo* info = bc_get_instruction_info(op);
        if (!info->name) {
            verify_error(ctx, pc, "instruction",
                        "Unknown opcode 0x%02X at PC %u", op, pc);
            valid = false;
            pc++;
            continue;
        }
        
        // Validate operands
        if (!verify_operand(ctx, pc, op, 0)) {
            valid = false;
        }
        
        // BC_CLOSURE_NEW has variable-length encoding: skip per-capture flag bytes.
        if (op == BC_CLOSURE_NEW && pc + 3 < ctx->code_end) {
            uint8_t const caps = mod->code[pc + 3];
            pc += 1 + 3 + caps;
        } else {
            pc += 1 + info->operand_size;
        }
    }
    
    // Verify stack balance
    if (valid) {
        valid = verify_stack_balance(ctx, func);
    }
    
    return valid;
}

// ============================================================================
// Public API
// ============================================================================

bool bc_verify(const BCModule* module) {
    if (!module) return false;
    
    BCVerifyContext ctx = {};
    ctx.module = module;
    
    bool valid = true;
    
    // Verify header
    valid = verify_header(&ctx) && valid;
    
    // Verify constant pool
    valid = verify_constant_pool(&ctx) && valid;
    
    // Verify function table
    valid = verify_function_table(&ctx) && valid;
    
    // Verify each function
    for (size_t i = 0; i < module->func_table.count; i++) {
        valid = verify_function(&ctx, (uint32_t)i) && valid;
    }
    
    // Print errors
    if (ctx.error_count > 0) {
        fprintf(stderr, "Bytecode verification failed with %zu errors:\n", 
                ctx.error_count);
        for (size_t i = 0; i < ctx.error_count; i++) {
            fprintf(stderr, "  [%s] @0x%04X: %s\n",
                   ctx.errors[i].category,
                   ctx.errors[i].offset,
                   ctx.errors[i].message);
        }
    }
    
    vj_heap_free(ctx.stack_states);
    
    return valid && ctx.error_count == 0;
}

BCVerifyResult bc_verify_detailed(const BCModule* module) {
    BCVerifyResult result = {};
    
    if (!module) {
        result.error_count = 1;
        result.errors = static_cast<decltype(result.errors)>(vj_heap_alloc(sizeof(char*)));
        result.errors[0] = vj_heap_strdup("Module is nullptr");
        return result;
    }
    
    BCVerifyContext ctx = {};
    ctx.module = module;
    
    // Run all verifications
    verify_header(&ctx);
    verify_constant_pool(&ctx);
    verify_function_table(&ctx);
    
    for (size_t i = 0; i < module->func_table.count; i++) {
        verify_function(&ctx, (uint32_t)i);
    }
    
    // Convert errors to result
    result.is_valid = (ctx.error_count == 0);
    result.error_count = ctx.error_count;
    
    if (ctx.error_count > 0) {
        result.errors = static_cast<decltype(result.errors)>(vj_heap_alloc(ctx.error_count * sizeof(char*)));
        for (size_t i = 0; i < ctx.error_count; i++) {
            char buf[512];
            snprintf(buf, sizeof(buf), "[%s] @0x%04X: %s",
                    ctx.errors[i].category,
                    ctx.errors[i].offset,
                    ctx.errors[i].message);
            result.errors[i] = vj_heap_strdup(buf);
        }
    }
    
    vj_heap_free(ctx.stack_states);
    
    return result;
}

void bc_verify_result_free(BCVerifyResult* result) {
    if (!result) return;
    
    for (size_t i = 0; i < result->error_count; i++) {
        vj_heap_free(result->errors[i]);
    }
    vj_heap_free(result->errors);
    result->errors = nullptr;
    result->error_count = 0;
}

} // namespace vj::codegen
