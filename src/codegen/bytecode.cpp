/**
 * @file bytecode.c
 * @brief VJ Language Bytecode Implementation
 */

#include <cstdint>
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include "../utils/vj_alloc.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir.hpp"

#include "vj/bytecode_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>
#include <mutex>
#include <string>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/mman.h>
#endif

#define bc_get_instruction_info bc_get_instruction_info_impl
#define bc_opcode_name bc_opcode_name_impl
#define bc_opcode_stack_effect bc_opcode_stack_effect_impl
#define bc_opcode_operand_size bc_opcode_operand_size_impl
#define bc_module_create bc_module_create_impl
#define bc_module_retain bc_module_retain_impl
#define bc_module_destroy bc_module_destroy_impl
#define bc_module_get_name bc_module_get_name_impl
#define bc_module_add_initializer bc_module_add_initializer_impl
#define bc_metadata_data bc_metadata_data_impl
#define bc_module_set_metadata_profile bc_module_set_metadata_profile_impl
#define bc_module_metadata_profile bc_module_metadata_profile_impl
#define bc_module_metadata_identity bc_module_metadata_identity_impl
#define bc_const_add_int bc_const_add_int_impl
#define bc_const_add_float bc_const_add_float_impl
#define bc_const_add_string bc_const_add_string_impl
#define bc_const_get bc_const_get_impl
#define bc_const_get_string bc_const_get_string_impl
#define bc_const_add_type bc_const_add_type_impl
#define bc_func_add bc_func_add_impl
#define bc_func_get bc_func_get_impl
#define bc_func_find bc_func_find_impl
#define bc_module_add_async_resume_point bc_module_add_async_resume_point_impl
#define bc_module_remove_async_resume_points bc_module_remove_async_resume_points_impl
#define bc_module_find_async_resume_point bc_module_find_async_resume_point_impl
#define bc_emit_op bc_emit_op_impl
#define bc_emit_op_u8 bc_emit_op_u8_impl
#define bc_emit_op_u16 bc_emit_op_u16_impl
#define bc_emit_op_u32 bc_emit_op_u32_impl
#define bc_emit_op_i16 bc_emit_op_i16_impl
#define bc_emit_u8_raw bc_emit_u8_raw_impl
#define bc_emit_u16_raw bc_emit_u16_raw_impl
#define bc_get_code_pos bc_get_code_pos_impl
#define bc_patch_u16 bc_patch_u16_impl
#define bc_patch_u32 bc_patch_u32_impl
#define bc_debug_reset_function bc_debug_reset_function_impl
#define bc_debug_add_line bc_debug_add_line_impl
#define bc_debug_line_at bc_debug_line_at_impl
#define bc_debug_add_local bc_debug_add_local_impl
#define bc_debug_add_local_typed bc_debug_add_local_typed_impl
#define bc_collect_stats bc_collect_stats_impl
#define bc_print_stats bc_print_stats_impl
#define bc_disassemble_instruction bc_disassemble_instruction_impl
#define bc_disassemble_function bc_disassemble_function_impl
#define bc_disassemble_module bc_disassemble_module_impl
#define bc_print_disassembly bc_print_disassembly_impl

namespace vj::codegen {


// ============================================================================
// Instruction Information Table
// ============================================================================

// Stack effect: -128 means variable (depends on operand)
static const BCInstructionInfo instruction_table[256] = { // NOLINT(readability-identifier-naming): legacy table symbol
    // Stack Operations (0x00-0x0F)
    [BC_NOP] = {"nop", 0, 0, BC_INST_FLAG_NONE},
    [BC_POP] = {"pop", -1, 0, BC_INST_FLAG_NONE},
    [BC_DUP] = {"dup", 1, 0, BC_INST_FLAG_NONE},
    [BC_DUP2] = {"dup2", 2, 0, BC_INST_FLAG_NONE},
    [BC_SWAP] = {"swap", 0, 0, BC_INST_FLAG_NONE},
    [BC_ROT] = {"rot", 0, 0, BC_INST_FLAG_NONE},

    // Load Constants (0x10-0x1F)
    [BC_CONST_NULL] = {"const_null", 1, 0, BC_INST_FLAG_CONST},
    [BC_CONST_TRUE] = {"const_true", 1, 0, BC_INST_FLAG_CONST},
    [BC_CONST_FALSE] = {"const_false", 1, 0, BC_INST_FLAG_CONST},
    [BC_CONST_I8] = {"const_i8", 1, 1, BC_INST_FLAG_CONST},
    [BC_CONST_I16] = {"const_i16", 1, 2, BC_INST_FLAG_CONST},
    [BC_CONST_I32] = {"const_i32", 1, 4, BC_INST_FLAG_CONST},
    [BC_CONST_I64] = {"const_i64", 1, 8, BC_INST_FLAG_CONST},
    [BC_CONST_F32] = {"const_f32", 1, 4, BC_INST_FLAG_CONST},
    [BC_CONST_F64] = {"const_f64", 1, 8, BC_INST_FLAG_CONST},
    [BC_CONST] = {"const", 1, 2, BC_INST_FLAG_CONST},
    [BC_CONST_W] = {"const_w", 1, 4, BC_INST_FLAG_CONST | BC_INST_FLAG_WIDE},

    // Local Variable Operations (0x20-0x2F)
    [BC_LOAD_LOCAL] = {"load_local", 1, 1, BC_INST_FLAG_NONE},
    [BC_LOAD_LOCAL_W] = {"load_local_w", 1, 2, BC_INST_FLAG_WIDE},
    [BC_STORE_LOCAL] = {"store_local", -1, 1, BC_INST_FLAG_NONE},
    [BC_STORE_LOCAL_W] = {"store_local_w", -1, 2, BC_INST_FLAG_WIDE},
    [BC_LOAD_LOCAL_0] = {"load_local_0", 1, 0, BC_INST_FLAG_NONE},
    [BC_LOAD_LOCAL_1] = {"load_local_1", 1, 0, BC_INST_FLAG_NONE},
    [BC_LOAD_LOCAL_2] = {"load_local_2", 1, 0, BC_INST_FLAG_NONE},
    [BC_LOAD_LOCAL_3] = {"load_local_3", 1, 0, BC_INST_FLAG_NONE},
    [BC_STORE_LOCAL_0] = {"store_local_0", -1, 0, BC_INST_FLAG_NONE},
    [BC_STORE_LOCAL_1] = {"store_local_1", -1, 0, BC_INST_FLAG_NONE},
    [BC_STORE_LOCAL_2] = {"store_local_2", -1, 0, BC_INST_FLAG_NONE},
    [BC_STORE_LOCAL_3] = {"store_local_3", -1, 0, BC_INST_FLAG_NONE},

    // Global Variable Operations (0x30-0x3F)
    [BC_LOAD_GLOBAL] = {"load_global", 1, 2, BC_INST_FLAG_NONE},
    [BC_STORE_GLOBAL] = {"store_global", -1, 2, BC_INST_FLAG_NONE},
    [BC_LOAD_GLOBAL_W] = {"load_global_w", 1, 4, BC_INST_FLAG_WIDE},
    [BC_STORE_GLOBAL_W] = {"store_global_w", -1, 4, BC_INST_FLAG_WIDE},

    // Integer Arithmetic (0x40-0x4F)
    [BC_I_ADD] = {"i_add", -1, 0, BC_INST_FLAG_NONE},
    [BC_I_SUB] = {"i_sub", -1, 0, BC_INST_FLAG_NONE},
    [BC_I_MUL] = {"i_mul", -1, 0, BC_INST_FLAG_NONE},
    [BC_I_DIV] = {"i_div", -1, 0, BC_INST_FLAG_NONE},
    [BC_I_MOD] = {"i_mod", -1, 0, BC_INST_FLAG_NONE},
    [BC_I_NEG] = {"i_neg", 0, 0, BC_INST_FLAG_NONE},
    [BC_I_INC] = {"i_inc", 0, 0, BC_INST_FLAG_NONE},
    [BC_I_DEC] = {"i_dec", 0, 0, BC_INST_FLAG_NONE},

    // Float Arithmetic (0x50-0x5F)
    [BC_F_ADD] = {"f_add", -1, 0, BC_INST_FLAG_NONE},
    [BC_F_SUB] = {"f_sub", -1, 0, BC_INST_FLAG_NONE},
    [BC_F_MUL] = {"f_mul", -1, 0, BC_INST_FLAG_NONE},
    [BC_F_DIV] = {"f_div", -1, 0, BC_INST_FLAG_NONE},
    [BC_F_NEG] = {"f_neg", 0, 0, BC_INST_FLAG_NONE},

    // Bitwise Operations (0x60-0x6F)
    [BC_BIT_AND] = {"bit_and", -1, 0, BC_INST_FLAG_NONE},
    [BC_BIT_OR] = {"bit_or", -1, 0, BC_INST_FLAG_NONE},
    [BC_BIT_XOR] = {"bit_xor", -1, 0, BC_INST_FLAG_NONE},
    [BC_BIT_NOT] = {"bit_not", 0, 0, BC_INST_FLAG_NONE},
    [BC_SHL] = {"shl", -1, 0, BC_INST_FLAG_NONE},
    [BC_SHR] = {"shr", -1, 0, BC_INST_FLAG_NONE},
    [BC_SAR] = {"sar", -1, 0, BC_INST_FLAG_NONE},

    // Comparison Operations (0x70-0x7F)
    [BC_CMP_EQ] = {"cmp_eq", -1, 0, BC_INST_FLAG_NONE},
    [BC_CMP_NE] = {"cmp_ne", -1, 0, BC_INST_FLAG_NONE},
    [BC_CMP_LT] = {"cmp_lt", -1, 0, BC_INST_FLAG_NONE},
    [BC_CMP_LE] = {"cmp_le", -1, 0, BC_INST_FLAG_NONE},
    [BC_CMP_GT] = {"cmp_gt", -1, 0, BC_INST_FLAG_NONE},
    [BC_CMP_GE] = {"cmp_ge", -1, 0, BC_INST_FLAG_NONE},
    [BC_CMP_EQ_F] = {"cmp_eq_f", -1, 0, BC_INST_FLAG_NONE},
    [BC_CMP_LT_F] = {"cmp_lt_f", -1, 0, BC_INST_FLAG_NONE},

    // Logical Operations (0x80-0x8F)
    [BC_LOG_AND] = {"log_and", -1, 0, BC_INST_FLAG_NONE},
    [BC_LOG_OR] = {"log_or", -1, 0, BC_INST_FLAG_NONE},
    [BC_LOG_NOT] = {"log_not", 0, 0, BC_INST_FLAG_NONE},

    // Control Flow (0x90-0x9F)
    [BC_JUMP] = {"jump", 0, 2, BC_INST_FLAG_BRANCH},
    [BC_JUMP_W] = {"jump_w", 0, 4, BC_INST_FLAG_BRANCH | BC_INST_FLAG_WIDE},
    [BC_JUMP_IF_TRUE] = {"jump_if_true", -1, 2, BC_INST_FLAG_BRANCH},
    [BC_JUMP_IF_FALSE] = {"jump_if_false", -1, 2, BC_INST_FLAG_BRANCH},
    [BC_JUMP_IF_NULL] = {"jump_if_null", -1, 2, BC_INST_FLAG_BRANCH},
    [BC_JUMP_IF_NOT_NULL] = {"jump_if_not_null", -1, 2, BC_INST_FLAG_BRANCH},

    // Function Calls (0xA0-0xAF)
    [BC_CALL] = {"call", -128, 1, BC_INST_FLAG_CALL},  // argc8; callee is already on stack
    [BC_CALL_W] = {"call_w", -128, 5, BC_INST_FLAG_CALL | BC_INST_FLAG_WIDE},
    [BC_CALL_NATIVE] = {"call_native", -128, 3, BC_INST_FLAG_CALL},
    [BC_TAIL_CALL] = {"tail_call", -128, 1, BC_INST_FLAG_CALL | BC_INST_FLAG_RETURN},
    [BC_RETURN] = {"return", -1, 0, BC_INST_FLAG_RETURN},
    [BC_RETURN_VOID] = {"return_void", 0, 0, BC_INST_FLAG_RETURN},
    [BC_CALL_INTERFACE] = {"call_interface", -128, 5, BC_INST_FLAG_CALL},
    [BC_INTERFACE_WRAP] = {"interface_wrap", -128, 3, BC_INST_FLAG_NONE},
    [BC_CALL_LINKED] = {"call_linked", -128, 5, BC_INST_FLAG_CALL | BC_INST_FLAG_WIDE},

    // Type Conversions (0xB0-0xBF)
    [BC_I32_TO_I64] = {"i32_to_i64", 0, 0, BC_INST_FLAG_NONE},
    [BC_I64_TO_I32] = {"i64_to_i32", 0, 0, BC_INST_FLAG_NONE},
    [BC_I32_TO_F64] = {"i32_to_f64", 0, 0, BC_INST_FLAG_NONE},
    [BC_I64_TO_F64] = {"i64_to_f64", 0, 0, BC_INST_FLAG_NONE},
    [BC_F64_TO_I32] = {"f64_to_i32", 0, 0, BC_INST_FLAG_NONE},
    [BC_F64_TO_I64] = {"f64_to_i64", 0, 0, BC_INST_FLAG_NONE},
    [BC_F32_TO_F64] = {"f32_to_f64", 0, 0, BC_INST_FLAG_NONE},
    [BC_F64_TO_F32] = {"f64_to_f32", 0, 0, BC_INST_FLAG_NONE},

    // Array Operations (0xC0-0xCF)
    [BC_A_NEW] = {"a_new", 0, 2, BC_INST_FLAG_NONE},   // [size] -> [array]
    [BC_A_GET] = {"a_get", -1, 0, BC_INST_FLAG_NONE},  // [arr, idx] -> [val]
    [BC_A_SET] = {"a_set", -3, 0, BC_INST_FLAG_NONE},  // [arr, idx, val] -> []
    [BC_A_LEN] = {"a_len", 0, 0, BC_INST_FLAG_NONE},   // [arr] -> [len]
    [BC_A_SLICE] = {"a_slice", -2, 0, BC_INST_FLAG_NONE},
    [BC_A_PUSH] = {"a_push", -1, 0, BC_INST_FLAG_NONE},
    [BC_A_PUSH_DB_ROW] = {"a_push_db_row", -1, 4, BC_INST_FLAG_NONE},
    [BC_ITER_NEW] = {"iter_new", 0, 0, BC_INST_FLAG_NONE},         // [coll] -> [iter]
    [BC_ITER_NEXT] = {"iter_next", 1, 0, BC_INST_FLAG_NONE},       // [iter] -> [bool, val]
    [BC_ITER_UNPACK] = {"iter_unpack", -1, 0, BC_INST_FLAG_NONE},  // [val, idx] -> [elem]
    [BC_ITER_CLOSE] = {"iter_close", -1, 0, BC_INST_FLAG_NONE},    // [iter] -> []

    // String Operations (0xD0-0xDF)
    [BC_S_NEW] = {"s_new", 1, 2, BC_INST_FLAG_CONST},
    [BC_S_CONCAT] = {"s_concat", -1, 0, BC_INST_FLAG_NONE},
    [BC_S_GET] = {"s_get", -1, 0, BC_INST_FLAG_NONE},
    [BC_S_LEN] = {"s_len", 0, 0, BC_INST_FLAG_NONE},
    [BC_S_SUBSTR] = {"s_substr", -2, 0, BC_INST_FLAG_NONE},
    [BC_S_EQ] = {"s_eq", -1, 0, BC_INST_FLAG_NONE},
    [BC_S_CONCAT_PARTS] = {"s_concat_parts", 0, 0, BC_INST_FLAG_NONE},
    [BC_S_CONCAT_GUARD] = {"s_concat_guard", 1, 0, BC_INST_FLAG_NONE},

    // Object/Struct Operations (0xE0-0xEF)
    [BC_O_NEW] = {"o_new", 1, 2, BC_INST_FLAG_NONE},
    [BC_O_NEW_DYNAMIC] = {"o_new_dynamic", 1, 0, BC_INST_FLAG_NONE},
    [BC_O_GET] = {"o_get", 0, 2, BC_INST_FLAG_NONE},   // [obj] -> [val]
    [BC_O_SET] = {"o_set", -2, 2, BC_INST_FLAG_NONE},  // [obj, val] -> []
    [BC_O_INSTANCEOF] = {"o_instanceof", 0, 2, BC_INST_FLAG_NONE},
    [BC_VARIANT_NEW] = {"variant_new", -128, 5, BC_INST_FLAG_NONE},
    [BC_VARIANT_TAG] = {"variant_tag", 0, 0, BC_INST_FLAG_NONE},
    [BC_VARIANT_PAYLOAD] = {"variant_payload", 0, 0, BC_INST_FLAG_NONE},
    [BC_VARIANT_IS] = {"variant_is", -1, 0, BC_INST_FLAG_NONE},
    [BC_TYPE_IS] = {"type_is", -1, 0, BC_INST_FLAG_NONE},
    [BC_TRY_DISARM] = {"try_disarm", 0, 0, BC_INST_FLAG_NONE},

    // Closure Operations (0xF0-0xF3)
    [BC_CLOSURE_NEW] = {"closure_new", -128, 3, BC_INST_FLAG_NONE},  // func16, cap8
    [BC_CLOSURE_CALL] = {"closure_call", -128, 1, BC_INST_FLAG_CALL},
    [BC_LOAD_CAPTURE] = {"load_capture", 1, 1, BC_INST_FLAG_NONE},
    [BC_STORE_CAPTURE] = {"store_capture", -1, 1, BC_INST_FLAG_NONE},

    // Exception Handling (0xF4-0xF7)
    [BC_TRY] = {"try", 0, 4, BC_INST_FLAG_NONE},  // catch_off16, finally_off16
    [BC_TRY_END] = {"try_end", 0, 0, BC_INST_FLAG_NONE},
    [BC_THROW] = {"throw", -1, 0, BC_INST_FLAG_NONE},
    [BC_CATCH] = {"catch", 1, 0, BC_INST_FLAG_NONE},

    // Debug/Special (0xF8-0xFF)
    [BC_BREAKPOINT] = {"breakpoint", 0, 0, BC_INST_FLAG_NONE},
    [BC_FINALLY] = {"finally", 0, 0, BC_INST_FLAG_NONE},
    [BC_FINALLY_END] = {"finally_end", 0, 0, BC_INST_FLAG_NONE},
    [BC_PRINT] = {"print", -1, 0, BC_INST_FLAG_NONE},
    [BC_HALT] = {"halt", 0, 0, BC_INST_FLAG_RETURN},
    [BC_RETHROW] = {"rethrow", 0, 0, BC_INST_FLAG_NONE},
    [BC_EXTENDED] = {"extended", 0, 1, BC_INST_FLAG_NONE},
    [BC_INVALID] = {"invalid", 0, 0, BC_INST_FLAG_NONE},
};

// ============================================================================
// Instruction Information API
// ============================================================================

const BCInstructionInfo* bc_get_instruction_info(BCOpcode op) {
    if (op > 255) {
        return nullptr;
    }
    return &instruction_table[op];
}

const char* bc_opcode_name(BCOpcode op) {
    if (op > 255) {
        return "unknown";
    }
    const char* name = instruction_table[op].name;
    return name ? name : "unknown";
}

int bc_opcode_stack_effect(BCOpcode op) {
    if (op > 255) {
        return 0;
    }
    return instruction_table[op].stack_effect;
}

int bc_opcode_operand_size(BCOpcode op) {
    if (op > 255) {
        return 0;
    }
    return instruction_table[op].operand_size;
}

// ============================================================================
// Module Lifecycle
// ============================================================================

static std::atomic<uint64_t> g_next_runtime_identity{1};

struct BCModuleOwnershipEntry {
    BCModule* module;
    uint32_t references;
    BCModuleOwnershipEntry* next;
};

static std::mutex g_module_ownership_mutex;
static BCModuleOwnershipEntry** g_module_ownership_buckets = nullptr;
static size_t g_module_ownership_bucket_count = 0;
static size_t g_module_ownership_entry_count = 0;

static size_t module_ownership_bucket(const BCModule* module, size_t count) {
    uint64_t key = static_cast<uint64_t>(
        reinterpret_cast<uintptr_t>(module));
    key ^= key >> 33U;
    key *= UINT64_C(0xff51afd7ed558ccd);
    key ^= key >> 33U;
    key *= UINT64_C(0xc4ceb9fe1a85ec53);
    key ^= key >> 33U;
    return static_cast<size_t>(key) & (count - 1U);
}

static bool module_ownership_register(BCModuleOwnershipEntry* entry) {
    std::lock_guard<std::mutex> lock(g_module_ownership_mutex);
    if (g_module_ownership_bucket_count == 0 ||
        (g_module_ownership_entry_count + 1U) * 4U >=
            g_module_ownership_bucket_count * 3U) {
        const size_t next_count = g_module_ownership_bucket_count == 0
            ? 64U : g_module_ownership_bucket_count * 2U;
        if (next_count < g_module_ownership_bucket_count) return false;
        auto** const buckets = static_cast<BCModuleOwnershipEntry**>(
            vj_heap_calloc(next_count, sizeof(BCModuleOwnershipEntry*)));
        if (!buckets) return false;
        for (size_t index = 0; index < g_module_ownership_bucket_count; ++index) {
            BCModuleOwnershipEntry* current = g_module_ownership_buckets[index];
            while (current) {
                BCModuleOwnershipEntry* const next = current->next;
                const size_t bucket = module_ownership_bucket(current->module,
                                                               next_count);
                current->next = buckets[bucket];
                buckets[bucket] = current;
                current = next;
            }
        }
        vj_heap_free(g_module_ownership_buckets);
        g_module_ownership_buckets = buckets;
        g_module_ownership_bucket_count = next_count;
    }
    const size_t bucket = module_ownership_bucket(
        entry->module, g_module_ownership_bucket_count);
    entry->next = g_module_ownership_buckets[bucket];
    g_module_ownership_buckets[bucket] = entry;
    ++g_module_ownership_entry_count;
    return true;
}

BCModule* bc_module_create(const char* name) {
    BCModule* module = static_cast<BCModule*>(vj_heap_calloc(1, sizeof(BCModule)));
    if (!module) {
        return nullptr;
    }

    module->name = name ? vj_heap_strdup(name) : vj_heap_strdup("unnamed");
    if (!module->name) {
        vj_heap_free(module);
        return nullptr;
    }

    // Initialize header
    module->header.magic = BC_MAGIC;
    module->header.version_major = BC_VERSION_MAJOR;
    module->header.version_minor = BC_VERSION_MINOR;
    module->header.version_patch = BC_VERSION_PATCH;
    module->header.flags = 0;

    // Initialize constant pool
    module->const_pool.entries = nullptr;
    module->const_pool.count = 0;
    module->const_pool.capacity = 0;
    module->const_pool.string_data = nullptr;
    module->const_pool.string_size = 0;
    module->const_pool.string_capacity = 0;

    // Initialize function table
    module->func_table.functions = nullptr;
    module->func_table.count = 0;
    module->func_table.capacity = 0;
    module->async_resume_points = nullptr;
    module->async_resume_point_count = 0;
    module->async_resume_point_capacity = 0;

    // Initialize code section
    module->code = nullptr;
    module->code_size = 0;
    module->code_capacity = 0;
    module->code_relocation_callback = nullptr;
    module->code_relocation_context = nullptr;

    // Debug info
    module->debug_info = nullptr;
    module->debug_count = 0;
    module->source_file = nullptr;
    module->initializer_names = nullptr;
    module->initializer_function_indices = nullptr;
    module->initializer_count = 0;
    module->initializer_capacity = 0;
    module->entry_function_index = UINT32_MAX;
    module->artifact_manifest = nullptr;
    module->artifact_manifest_size = 0;
    module->startup_execution_index = nullptr;
    module->startup_execution_index_size = 0;
    module->startup_execution_index_owned = false;
    module->native_tier_input = nullptr;
    module->native_tier_input_size = 0;
    module->native_tier_input_owned = false;
    module->metadata = nullptr;
    module->metadata_size = 0;
    module->metadata_profile = BC_METADATA_PROFILE_STANDARD;
    module->metadata_identity = 0;
    module->backing_mapping = nullptr;
    module->backing_mapping_size = 0;
    module->mapped_lazy_bodies = false;
    module->mapped_body_slices = nullptr;
    module->mapped_body_slice_count = 0;
    module->mapped_body_slices_owned = false;
    module->runtime_identity = g_next_runtime_identity.fetch_add(
        1, std::memory_order_relaxed);
    if (module->runtime_identity == 0) {
        module->runtime_identity = g_next_runtime_identity.fetch_add(
            1, std::memory_order_relaxed);
    }

    auto* ownership = static_cast<BCModuleOwnershipEntry*>(
        vj_heap_calloc(1, sizeof(BCModuleOwnershipEntry)));
    if (!ownership) {
        vj_heap_free(module->name);
        vj_heap_free(module);
        return nullptr;
    }
    ownership->module = module;
    ownership->references = 1;
    ownership->next = nullptr;
    if (!module_ownership_register(ownership)) {
        vj_heap_free(ownership);
        vj_heap_free(module->name);
        vj_heap_free(module);
        return nullptr;
    }

    return module;
}

bool bc_module_retain(BCModule* module) {
    if (!module) return false;
    std::lock_guard<std::mutex> lock(g_module_ownership_mutex);
    if (g_module_ownership_bucket_count == 0) return false;
    const size_t bucket = module_ownership_bucket(
        module, g_module_ownership_bucket_count);
    for (BCModuleOwnershipEntry* entry = g_module_ownership_buckets[bucket];
         entry; entry = entry->next) {
        if (entry->module != module) continue;
        if (entry->references == UINT32_MAX) return false;
        ++entry->references;
        return true;
    }
    return false;
}

void bc_module_destroy(BCModule* module) {
    if (!module) {
        return;
    }

    BCModuleOwnershipEntry* released = nullptr;
    {
        std::lock_guard<std::mutex> lock(g_module_ownership_mutex);
        if (g_module_ownership_bucket_count == 0) return;
        const size_t bucket = module_ownership_bucket(
            module, g_module_ownership_bucket_count);
        BCModuleOwnershipEntry** link = &g_module_ownership_buckets[bucket];
        while (*link && (*link)->module != module) link = &(*link)->next;
        if (!*link) return;
        BCModuleOwnershipEntry* const entry = *link;
        if (--entry->references != 0) return;
        *link = entry->next;
        --g_module_ownership_entry_count;
        released = entry;
    }
    vj_heap_free(released);

    // A final release must not leave a callback into an owner whose lease has
    // already ended.
    module->code_relocation_callback = nullptr;
    module->code_relocation_context = nullptr;

    vj_heap_free(module->name);
    vj_heap_free(module->source_file);
    if (module->initializer_names) {
        for (size_t i = 0; i < module->initializer_count; i++) {
            vj_heap_free(module->initializer_names[i]);
        }
        vj_heap_free(module->initializer_names);
    }
    vj_heap_free(module->initializer_function_indices);
    if (!module->backing_mapping) {
        vj_heap_free(module->artifact_manifest);
    }
    if (module->startup_execution_index_owned) {
        vj_heap_free(const_cast<uint8_t*>(module->startup_execution_index));
    }
    if (module->native_tier_input_owned) {
        vj_heap_free(module->native_tier_input);
    }
    if (!module->backing_mapping) {
        vj_heap_free(module->metadata);
    }

    // Free constant pool
    vj_heap_free(module->const_pool.entries);
    if (!module->backing_mapping) {
        vj_heap_free(module->const_pool.string_data);
    }

    // Free function table
    for (size_t i = 0; i < module->call_type_graph_count; ++i) {
        const uintptr_t graph_address = reinterpret_cast<uintptr_t>(
            module->call_type_graphs[i].data);
        const uintptr_t mapping_address = reinterpret_cast<uintptr_t>(
            module->backing_mapping);
        const bool graph_is_backed = module->backing_mapping &&
            module->backing_mapping_size <= UINTPTR_MAX - mapping_address &&
            graph_address >= mapping_address &&
            module->call_type_graphs[i].size <= UINTPTR_MAX - graph_address &&
            graph_address + module->call_type_graphs[i].size <=
                mapping_address + module->backing_mapping_size;
        if (!graph_is_backed) {
            vj_heap_free(module->call_type_graphs[i].data);
        }
    }
    vj_heap_free(module->call_type_graphs);
    for (size_t i = 0; i < module->func_table.count; ++i) {
        vj_heap_free(module->func_table.functions[i].parameter_constraints);
    }
    vj_heap_free(module->func_table.functions);
    vj_heap_free(module->async_resume_points);
    if (module->mapped_body_slices) {
        if (module->mapped_body_slices_owned) {
            for (size_t i = 0; i < module->mapped_body_slice_count; ++i) {
                vj_heap_free(const_cast<uint8_t*>(module->mapped_body_slices[i].data));
            }
        }
        vj_heap_free(module->mapped_body_slices);
    }

    // Free code
    if (!module->backing_mapping ||
        (module->header.flags & BC_FLAG_STARTUP_BODY_SLICES) != 0) {
        vj_heap_free(module->code);
    }

    // Free debug info
    if (module->debug_info) {
        for (size_t i = 0; i < module->debug_count; i++) {
            vj_heap_free(module->debug_info[i].lines);
            vj_heap_free(module->debug_info[i].locals);
        }
        vj_heap_free(module->debug_info);
    }

    if (module->retained_ir && module->retained_ir_destroy) {
        module->retained_ir_destroy(module->retained_ir);
    }
    if (module->owned_compiler_arena) {
        arena_destroy(module->owned_compiler_arena);
        module->owned_compiler_arena = nullptr;
    }
#if defined(__unix__) || defined(__APPLE__)
    if (module->backing_mapping && module->backing_mapping_size > 0) {
        munmap(const_cast<void*>(module->backing_mapping), module->backing_mapping_size);
    }
#endif
    vj_heap_free(module);
}

const char* bc_module_get_name(const BCModule* module) {
    return module ? module->name : nullptr;
}

bool bc_module_add_initializer(BCModule* module, const char* name, size_t length) {
    if (!module || !name || length == 0 || length > BC_MAX_INITIALIZER_NAME_SIZE ||
        module->initializer_count >= BC_MAX_INITIALIZERS) {
        return false;
    }
    if (module->initializer_count == module->initializer_capacity) {
        size_t new_capacity = module->initializer_capacity == 0 ? 8 : module->initializer_capacity * 2;
        if (new_capacity > BC_MAX_INITIALIZERS) new_capacity = BC_MAX_INITIALIZERS;
        char** names = static_cast<char**>(vj_heap_realloc(
            module->initializer_names, new_capacity * sizeof(char*)));
        if (!names) return false;
        module->initializer_names = names;
        module->initializer_capacity = new_capacity;
    }
    char* copy = static_cast<char*>(vj_heap_alloc(length + 1));
    if (!copy) return false;
    memcpy(copy, name, length);
    copy[length] = '\0';
    module->initializer_names[module->initializer_count++] = copy;
    return true;
}

const uint8_t* bc_metadata_data(const BCModule* module, size_t* size_out) {
    if (size_out) {
        *size_out = module ? module->metadata_size : 0;
    }
    return module ? module->metadata : nullptr;
}

bool bc_module_set_metadata_profile(BCModule* module, BCMetadataProfile profile) {
    if (!module) return false;
    if (profile != BC_METADATA_PROFILE_MINIMAL &&
        profile != BC_METADATA_PROFILE_STANDARD &&
        profile != BC_METADATA_PROFILE_FULL) {
        return false;
    }
    module->metadata_profile = profile;
    return true;
}

BCMetadataProfile bc_module_metadata_profile(const BCModule* module) {
    return module ? module->metadata_profile : BC_METADATA_PROFILE_MINIMAL;
}

uint64_t bc_module_metadata_identity(const BCModule* module) {
    return module ? module->metadata_identity : 0;
}

// ============================================================================
// Constant Pool Implementation
// ============================================================================

static bool bc_const_pool_grow(BCConstPool* pool) {
    size_t new_capacity = pool->capacity == 0 ? 64 : pool->capacity * 2;
    if (new_capacity > BC_MAX_CONSTANTS) {
        new_capacity = BC_MAX_CONSTANTS;
        if (pool->count >= new_capacity) {
            return false;
        }
    }

    BCConstant* new_entries =
        static_cast<BCConstant*>(vj_heap_realloc(pool->entries, new_capacity * sizeof(BCConstant)));
    if (!new_entries) {
        return false;
    }

    pool->entries = new_entries;
    pool->capacity = new_capacity;
    return true;
}

static bool bc_string_table_grow(BCConstPool* pool, size_t needed) {
    size_t new_capacity = pool->string_capacity;
    if (new_capacity == 0) {
        new_capacity = 1024;
    }

    while (new_capacity < pool->string_size + needed) {
        new_capacity *= 2;
    }

    char* new_data = static_cast<char*>(vj_heap_realloc(pool->string_data, new_capacity));
    if (!new_data) {
        return false;
    }

    pool->string_data = new_data;
    pool->string_capacity = new_capacity;
    return true;
}

uint32_t bc_const_add_int(BCModule* module, int64_t value) {
    if (!module) {
        return UINT32_MAX;
    }

    BCConstPool* pool = &module->const_pool;

    // Check for existing constant
    for (size_t i = 0; i < pool->count; i++) {
        BCConstant const* c = &pool->entries[i];
        if ((c->type == BC_TYPE_I32 || c->type == BC_TYPE_I64) && c->value.i64 == value) {
            return (uint32_t)i;
        }
    }

    // Add new constant
    if (pool->count >= pool->capacity) {
        if (!bc_const_pool_grow(pool)) {
            return UINT32_MAX;
        }
    }

    BCConstant* c = &pool->entries[pool->count];
    c->type = (value >= INT32_MIN && value <= INT32_MAX) ? BC_TYPE_I32 : BC_TYPE_I64;
    c->value.i64 = value;

    return (uint32_t)pool->count++;
}

uint32_t bc_const_add_float(BCModule* module, double value) {
    if (!module) {
        return UINT32_MAX;
    }

    BCConstPool* pool = &module->const_pool;

    // Check for existing constant
    for (size_t i = 0; i < pool->count; i++) {
        BCConstant const* c = &pool->entries[i];
        if (c->type == BC_TYPE_F64 && c->value.f64 == value) {
            return (uint32_t)i;
        }
    }

    // Add new constant
    if (pool->count >= pool->capacity) {
        if (!bc_const_pool_grow(pool)) {
            return UINT32_MAX;
        }
    }

    BCConstant* c = &pool->entries[pool->count];
    c->type = BC_TYPE_F64;
    c->value.f64 = value;

    return (uint32_t)pool->count++;
}

uint32_t bc_const_add_string(BCModule* module, const char* str, size_t length) {
    if (!module || (!str && length != 0)) {
        return UINT32_MAX;
    }

    BCConstPool* pool = &module->const_pool;

    // Check for existing string
    for (size_t i = 0; i < pool->count; i++) {
        BCConstant const* c = &pool->entries[i];
        if (c->type == BC_TYPE_STRING && c->value.string.length == length) {
            const char* existing = pool->string_data + c->value.string.offset;
            if (length == 0 || memcmp(existing, str, length) == 0) {
                return (uint32_t)i;
            }
        }
    }

    // Add string to string table
    if (pool->string_size + length + 1 > pool->string_capacity) {
        if (!bc_string_table_grow(pool, length + 1)) {
            return UINT32_MAX;
        }
    }

    uint32_t const offset = (uint32_t)pool->string_size;
    if (length > 0) {
        memcpy(pool->string_data + offset, str, length);
    }
    pool->string_data[offset + length] = '\0';  // Null terminate
    pool->string_size += length + 1;

    // Add constant entry
    if (pool->count >= pool->capacity) {
        if (!bc_const_pool_grow(pool)) {
            return UINT32_MAX;
        }
    }

    BCConstant* c = &pool->entries[pool->count];
    c->type = BC_TYPE_STRING;
    c->value.string.offset = offset;
    c->value.string.length = (uint32_t)length;

    return (uint32_t)pool->count++;
}

const BCConstant* bc_const_get(const BCModule* module, uint32_t index) {
    if (!module || index >= module->const_pool.count) {
        return nullptr;
    }
    return &module->const_pool.entries[index];
}

const char* bc_const_get_string(const BCModule* module, const BCConstant* constant) {
    if (!module || !constant || constant->type != BC_TYPE_STRING) {
        return nullptr;
    }
    return module->const_pool.string_data + constant->value.string.offset;
}

uint32_t bc_const_add_type(BCModule* module, BCTypeTag type_tag, const char* type_name) {
    if (!module) {
        return UINT32_MAX;
    }

    BCConstPool const* pool = &module->const_pool;

    // Create a type descriptor string: "type:<tag>:<name>". Type names carry
    // the complete struct field schema, so they are not bounded by the old
    // 256-byte stack buffer.
    std::string type_desc = "type:" + std::to_string(static_cast<int>(type_tag)) + ":" +
                            (type_name ? type_name : "");
    size_t const desc_len = type_desc.size();

    // Check for existing type with same descriptor
    for (size_t i = 0; i < pool->count; i++) {
        BCConstant const* c = &pool->entries[i];
        if (c->type == BC_TYPE_STRING && c->value.string.length == desc_len) {
            const char* existing = pool->string_data + c->value.string.offset;
            if (memcmp(existing, type_desc.data(), desc_len) == 0) {
                return (uint32_t)i;
            }
        }
    }

    // Add type as a string constant with special prefix
    return bc_const_add_string(module, type_desc.data(), desc_len);
}

uint32_t bc_const_add_nominal_object_impl(BCModule* module, uint64_t graph_identity,
                                          uint32_t local_type_id, uint32_t schema_idx) {
    if (!module || graph_identity == 0 || local_type_id == 0 ||
        schema_idx >= module->const_pool.count ||
        module->const_pool.entries[schema_idx].type != BC_TYPE_STRING) {
        return UINT32_MAX;
    }
    bool found_type = false;
    for (size_t graph_index = 0; graph_index < module->call_type_graph_count; ++graph_index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[graph_index];
        if (graph.identity != graph_identity || !graph.data || graph.size < 24) continue;
        uint32_t type_count = 0;
        for (size_t byte = 0; byte < 4; ++byte) {
            type_count |= uint32_t(graph.data[20 + byte]) << (byte * 8);
        }
        found_type = local_type_id <= type_count;
        break;
    }
    if (!found_type) return UINT32_MAX;
    BCConstPool* pool = &module->const_pool;
    for (size_t index = 0; index < pool->count; ++index) {
        const BCConstant& existing = pool->entries[index];
        if (existing.type == BC_TYPE_NOMINAL_OBJECT &&
            existing.value.nominal_object.graph_identity == graph_identity &&
            existing.value.nominal_object.local_type_id == local_type_id &&
            existing.value.nominal_object.schema_idx == schema_idx) {
            return static_cast<uint32_t>(index);
        }
    }
    if (pool->count >= pool->capacity && !bc_const_pool_grow(pool)) return UINT32_MAX;
    BCConstant& constant = pool->entries[pool->count];
    constant.type = BC_TYPE_NOMINAL_OBJECT;
    constant.value.nominal_object = {graph_identity, local_type_id, schema_idx};
    return static_cast<uint32_t>(pool->count++);
}

// ============================================================================
// Function Table Implementation
// ============================================================================

static bool bc_func_table_grow(BCFuncTable* table) {
    size_t new_capacity = table->capacity == 0 ? 16 : table->capacity * 2;
    if (new_capacity > BC_MAX_FUNCTIONS) {
        new_capacity = BC_MAX_FUNCTIONS;
        if (table->count >= new_capacity) {
            return false;
        }
    }

    BCFuncDef* new_funcs =
        static_cast<BCFuncDef*>(vj_heap_realloc(table->functions, new_capacity * sizeof(BCFuncDef)));
    if (!new_funcs) {
        return false;
    }

    table->functions = new_funcs;
    table->capacity = new_capacity;
    return true;
}

uint32_t bc_func_add(BCModule* module, const BCFuncDef* func) {
    if (!module || !func) {
        return UINT32_MAX;
    }

    if (func->constraint_count > func->param_count ||
        (!func->has_call_contract && func->constraint_count != 0) ||
        (func->constraint_count && !func->parameter_constraints) ||
        (func->has_call_contract && func->constraint_count != func->param_count)) {
        return UINT32_MAX;
    }
    // The source can be an alias within this same table. Snapshot it before
    // table growth and give each entry independent constraint ownership.
    BCFuncDef copy = *func;
    copy.parameter_constraints = nullptr;
    if (func->constraint_count) {
        const size_t bytes = func->constraint_count * sizeof(BCCallParameterConstraint);
        copy.parameter_constraints = static_cast<BCCallParameterConstraint*>(vj_heap_alloc(bytes));
        if (!copy.parameter_constraints) return UINT32_MAX;
        memcpy(copy.parameter_constraints, func->parameter_constraints, bytes);
    }
    BCFuncTable* table = &module->func_table;

    if (table->count >= table->capacity) {
        if (!bc_func_table_grow(table)) {
            vj_heap_free(copy.parameter_constraints);
            return UINT32_MAX;
        }
    }

    table->functions[table->count] = copy;
    return (uint32_t)table->count++;
}

const BCFuncDef* bc_func_get(const BCModule* module, uint32_t index) {
    if (!module || index >= module->func_table.count) {
        return nullptr;
    }
    return &module->func_table.functions[index];
}

uint32_t bc_func_find(const BCModule* module, const char* name) {
    if (!module || !name) {
        return UINT32_MAX;
    }

    for (size_t i = 0; i < module->func_table.count; i++) {
        const BCFuncDef* func = &module->func_table.functions[i];
        const BCConstant* name_const = bc_const_get(module, func->name_idx);
        if (name_const && name_const->type == BC_TYPE_STRING) {
            const char* func_name = bc_const_get_string(module, name_const);
            if (func_name && strcmp(func_name, name) == 0) {
                return (uint32_t)i;
            }
        }
    }

    return UINT32_MAX;
}

bool bc_module_add_async_resume_point(BCModule* module,
                                      const BCAsyncResumePoint* point) {
    if (!module || !point || point->function_index >= module->func_table.count ||
        point->suspend_offset >= point->resume_offset ||
        point->resume_offset > module->code_size) {
        return false;
    }
    if (module->async_resume_point_count == module->async_resume_point_capacity) {
        size_t const old_capacity = module->async_resume_point_capacity;
        size_t const new_capacity = old_capacity ? old_capacity * 2 : 8;
        auto* points = static_cast<BCAsyncResumePoint*>(vj_heap_realloc(
            module->async_resume_points, new_capacity * sizeof(BCAsyncResumePoint)));
        if (!points) return false;
        module->async_resume_points = points;
        module->async_resume_point_capacity = new_capacity;
    }
    module->async_resume_points[module->async_resume_point_count++] = *point;
    return true;
}

void bc_module_remove_async_resume_points(BCModule* module, uint32_t function_index) {
    if (!module) return;
    size_t write = 0;
    for (size_t read = 0; read < module->async_resume_point_count; ++read) {
        if (module->async_resume_points[read].function_index != function_index) {
            module->async_resume_points[write++] = module->async_resume_points[read];
        }
    }
    module->async_resume_point_count = write;
}

const BCAsyncResumePoint* bc_module_find_async_resume_point(
    const BCModule* module, uint32_t function_index, uint32_t resume_offset) {
    if (!module) return nullptr;
    for (size_t index = 0; index < module->async_resume_point_count; ++index) {
        const auto& point = module->async_resume_points[index];
        if (point.function_index == function_index && point.resume_offset == resume_offset) {
            return &point;
        }
    }
    return nullptr;
}

// ============================================================================
// Code Emission Implementation
// ============================================================================

static bool bc_code_grow(BCModule* module, size_t needed) {
    if (module->code_size + needed <= module->code_capacity) {
        return true;
    }

    size_t new_capacity = module->code_capacity;
    if (new_capacity == 0) {
        new_capacity = 1024;
    }

    while (new_capacity < module->code_size + needed) {
        new_capacity *= 2;
    }

    if (new_capacity > BC_MAX_CODE_SIZE) {
        return false;
    }

    const uint8_t* const old_code = module->code;
    const size_t old_code_size = module->code_size;
    uint8_t* new_code = static_cast<uint8_t*>(vj_heap_realloc(module->code, new_capacity));
    if (!new_code) {
        return false;
    }

    module->code = new_code;
    module->code_capacity = new_capacity;
    if (module->code_relocation_callback && old_code != new_code) {
        module->code_relocation_callback(module, old_code, new_code, old_code_size,
                                          module->code_relocation_context);
    }
    return true;
}

void bc_emit_op(BCModule* module, BCOpcode op) {
    if (!module) {
        return;
    }
    if (!bc_code_grow(module, 1)) {
        return;
    }

    module->code[module->code_size++] = (uint8_t)op;
}

void bc_emit_op_u8(BCModule* module, BCOpcode op, uint8_t operand) {
    if (!module) {
        return;
    }
    if (!bc_code_grow(module, 2)) {
        return;
    }

    module->code[module->code_size++] = (uint8_t)op;
    module->code[module->code_size++] = operand;
}

void bc_emit_op_u16(BCModule* module, BCOpcode op, uint16_t operand) {
    if (!module) {
        return;
    }
    if (!bc_code_grow(module, 3)) {
        return;
    }

    module->code[module->code_size++] = (uint8_t)op;
    // Little-endian encoding
    module->code[module->code_size++] = (uint8_t)(operand & 0xFF);
    module->code[module->code_size++] = (uint8_t)(operand >> 8);
}

void bc_emit_op_u32(BCModule* module, BCOpcode op, uint32_t operand) {
    if (!module) {
        return;
    }
    if (!bc_code_grow(module, 5)) {
        return;
    }

    module->code[module->code_size++] = (uint8_t)op;
    // Little-endian encoding
    module->code[module->code_size++] = (uint8_t)(operand & 0xFF);
    module->code[module->code_size++] = (uint8_t)((operand >> 8) & 0xFF);
    module->code[module->code_size++] = (uint8_t)((operand >> 16) & 0xFF);
    module->code[module->code_size++] = (uint8_t)(operand >> 24);
}

void bc_emit_op_i16(BCModule* module, BCOpcode op, int16_t operand) {
    bc_emit_op_u16(module, op, (uint16_t)operand);
}

void bc_emit_u8_raw(BCModule* module, uint8_t value) {
    if (!module) {
        return;
    }
    if (!bc_code_grow(module, 1)) {
        return;
    }

    module->code[module->code_size++] = value;
}

void bc_emit_u16_raw(BCModule* module, uint16_t value) {
    if (!module) {
        return;
    }
    if (!bc_code_grow(module, 2)) {
        return;
    }

    module->code[module->code_size++] = (uint8_t)(value & 0xFF);
    module->code[module->code_size++] = (uint8_t)(value >> 8);
}

uint32_t bc_get_code_pos(const BCModule* module) {
    return module ? (uint32_t)module->code_size : 0;
}

void bc_patch_u16(BCModule* module, uint32_t pos, uint16_t value) {
    if (!module || pos + 2 > module->code_size) {
        return;
    }

    module->code[pos] = (uint8_t)(value & 0xFF);
    module->code[pos + 1] = (uint8_t)(value >> 8);
}

void bc_patch_u32(BCModule* module, uint32_t pos, uint32_t value) {
    if (!module || pos + 4 > module->code_size) {
        return;
    }

    module->code[pos] = (uint8_t)(value & 0xFF);
    module->code[pos + 1] = (uint8_t)((value >> 8) & 0xFF);
    module->code[pos + 2] = (uint8_t)((value >> 16) & 0xFF);
    module->code[pos + 3] = (uint8_t)(value >> 24);
}

// ============================================================================
// Debug Info Implementation
// ============================================================================

static BCDebugInfo* bc_get_or_create_debug_info(BCModule* module, uint32_t func_idx) {
    if (!module) {
        return nullptr;
    }

    // Find existing
    for (size_t i = 0; i < module->debug_count; i++) {
        if (module->debug_info[i].func_idx == func_idx) {
            return &module->debug_info[i];
        }
    }

    // Create new
    BCDebugInfo* new_info = static_cast<BCDebugInfo*>(
        vj_heap_realloc(module->debug_info, (module->debug_count + 1) * sizeof(BCDebugInfo)));
    if (!new_info) {
        return nullptr;
    }

    module->debug_info = new_info;
    BCDebugInfo* info = &module->debug_info[module->debug_count++];
    memset(info, 0, sizeof(*info));
    info->func_idx = func_idx;

    return info;
}

void bc_debug_reset_function(BCModule* module, uint32_t func_idx) {
    if (!module || !module->debug_info) {
        return;
    }

    for (size_t i = 0; i < module->debug_count; i++) {
        BCDebugInfo* info = &module->debug_info[i];
        if (info->func_idx != func_idx) {
            continue;
        }

        vj_heap_free(info->lines);
        vj_heap_free(info->locals);
        info->lines = nullptr;
        info->line_count = 0;
        info->locals = nullptr;
        info->local_count = 0;
        return;
    }
}

void bc_debug_add_line(BCModule* module, uint32_t func_idx, uint32_t pc, uint32_t line) {
    BCDebugInfo* info = bc_get_or_create_debug_info(module, func_idx);
    if (!info) {
        return;
    }

    BCLineInfo* new_lines =
        static_cast<BCLineInfo*>(vj_heap_realloc(info->lines, (info->line_count + 1) * sizeof(BCLineInfo)));
    if (!new_lines) {
        return;
    }

    info->lines = new_lines;
    info->lines[info->line_count].pc = pc;
    info->lines[info->line_count].line = line;
    info->line_count++;
}

uint32_t bc_debug_line_at(const BCModule* module, uint32_t func_idx, uint32_t pc) {
    if (!module || !module->debug_info || module->debug_count == 0) {
        return 0;
    }

    for (size_t i = 0; i < module->debug_count; i++) {
        const BCDebugInfo* info = &module->debug_info[i];
        if (info->func_idx != func_idx || !info->lines || info->line_count == 0) {
            continue;
        }

        uint32_t line = info->lines[0].line;
        for (size_t j = 0; j < info->line_count; j++) {
            if (info->lines[j].pc <= pc) {
                line = info->lines[j].line;
            } else {
                break;
            }
        }
        return line;
    }
    return 0;
}

void bc_debug_add_local(BCModule* module, uint32_t func_idx, const char* name, uint16_t slot,
                        uint32_t start_pc, uint32_t end_pc) {
    if (!module || !name) {
        return;
    }

    BCDebugInfo* info = bc_get_or_create_debug_info(module, func_idx);
    if (!info) {
        return;
    }

    // Add name to constant pool
    uint32_t const name_idx = bc_const_add_string(module, name, strlen(name));
    if (name_idx == UINT32_MAX) {
        return;
    }

    BCLocalInfo* new_locals = static_cast<BCLocalInfo*>(
        vj_heap_realloc(info->locals, (info->local_count + 1) * sizeof(BCLocalInfo)));
    if (!new_locals) {
        return;
    }

    info->locals = new_locals;
    BCLocalInfo* local = &info->locals[info->local_count++];
    local->name_idx = name_idx;
    local->slot = slot;

    // Add type info to constant pool as a type descriptor
    // Type index 0 means unknown/any type
    local->type_idx = 0;

    local->start_pc = start_pc;
    local->end_pc = end_pc;
}

void bc_debug_add_local_typed(BCModule* module, uint32_t func_idx, const char* name, uint16_t slot,
                              BCTypeTag type_tag, const char* type_name, uint32_t start_pc,
                              uint32_t end_pc) {
    if (!module || !name) {
        return;
    }

    BCDebugInfo* info = bc_get_or_create_debug_info(module, func_idx);
    if (!info) {
        return;
    }

    // Add name to constant pool
    uint32_t const name_idx = bc_const_add_string(module, name, strlen(name));
    if (name_idx == UINT32_MAX) {
        return;
    }

    // Add type to constant pool
    uint32_t const type_idx = bc_const_add_type(module, type_tag, type_name);

    BCLocalInfo* new_locals = static_cast<BCLocalInfo*>(
        vj_heap_realloc(info->locals, (info->local_count + 1) * sizeof(BCLocalInfo)));
    if (!new_locals) {
        return;
    }

    info->locals = new_locals;
    BCLocalInfo* local = &info->locals[info->local_count++];
    local->name_idx = name_idx;
    local->slot = slot;
    local->type_idx = (uint16_t)(type_idx != UINT32_MAX ? type_idx : 0);
    local->start_pc = start_pc;
    local->end_pc = end_pc;
}

// ============================================================================
// Statistics Implementation
// ============================================================================

BCStats bc_collect_stats(const BCModule* module) {
    BCStats stats = {};

    if (!module) {
        return stats;
    }

    stats.total_code_size = module->code_size;
    stats.total_const_size =
        (module->const_pool.count * sizeof(BCConstant)) + module->const_pool.string_size;
    stats.function_count = module->func_table.count;
    stats.constant_count = module->const_pool.count;

    // Count debug info size
    for (size_t i = 0; i < module->debug_count; i++) {
        stats.total_debug_size += module->debug_info[i].line_count * sizeof(BCLineInfo);
        stats.total_debug_size += module->debug_info[i].local_count * sizeof(BCLocalInfo);
    }

    // Count instructions and opcodes
    size_t pc = 0;
    while (pc < module->code_size) {
        uint8_t const op = module->code[pc];
        stats.opcode_counts[op]++;
        stats.instruction_count++;

        pc += 1 + bc_opcode_operand_size((BCOpcode)op);
    }

    return stats;
}

void bc_print_stats(const BCStats* stats) {
    if (!stats) {
        printf("Bytecode Stats: nullptr\n");
        return;
    }

    printf("Bytecode Statistics:\n");
    printf("  Code size:       %zu bytes\n", stats->total_code_size);
    printf("  Constant size:   %zu bytes\n", stats->total_const_size);
    printf("  Debug size:      %zu bytes\n", stats->total_debug_size);
    printf("  Functions:       %zu\n", stats->function_count);
    printf("  Constants:       %zu\n", stats->constant_count);
    printf("  Instructions:    %zu\n", stats->instruction_count);

    // Show top 10 most used opcodes
    printf("\nMost used opcodes:\n");

    struct OpCount {
        int op;
        size_t count;
    };
    OpCount top[10] = {};

    for (int i = 0; i < 256; i++) {
        if (stats->opcode_counts[i] > 0) {
            // Insert into sorted list
            for (int j = 0; j < 10; j++) {
                if (stats->opcode_counts[i] > top[j].count) {
                    // Shift down
                    for (int k = 9; k > j; k--) {
                        top[k] = top[k - 1];
                    }
                    top[j].op = i;
                    top[j].count = stats->opcode_counts[i];
                    break;
                }
            }
        }
    }

    for (int i = 0; i < 10 && top[i].count > 0; i++) {
        printf("  %-16s %zu\n", bc_opcode_name((BCOpcode)top[i].op), top[i].count);
    }
}

// ============================================================================
// Disassembly Implementation
// ============================================================================

static uint16_t read_u16(const uint8_t* code) {
    return (uint16_t)code[0] | ((uint16_t)code[1] << 8);
}

static uint32_t read_u32(const uint8_t* code) {
    return (uint32_t)code[0] | ((uint32_t)code[1] << 8) | ((uint32_t)code[2] << 16) |
           ((uint32_t)code[3] << 24);
}

int bc_disassemble_instruction(const uint8_t* code, size_t offset, char* buffer,
                               size_t buffer_size) {
    if (!code || !buffer || buffer_size == 0) {
        return 0;
    }

    BCOpcode const op = (BCOpcode)code[offset];
    const BCInstructionInfo* info = bc_get_instruction_info(op);

    const uint8_t* operands = code + offset + 1;

    switch (info->operand_size) {
        case 0:
            snprintf(buffer, buffer_size, "%04zx: %s", offset,
                     info->name ? info->name : "unknown");
            break;
        case 1:
            snprintf(buffer, buffer_size, "%04zx: %-16s %d", offset, info->name, operands[0]);
            break;
        case 2:
            snprintf(buffer, buffer_size, "%04zx: %-16s %d", offset, info->name,
                     (int16_t)read_u16(operands));
            break;
        case 3:  // func16, argc8
            snprintf(buffer, buffer_size, "%04zx: %-16s func=%d, argc=%d", offset,
                     info->name, read_u16(operands), operands[2]);
            break;
        case 4:
            snprintf(buffer, buffer_size, "%04zx: %-16s %d", offset, info->name,
                     (int32_t)read_u32(operands));
            break;
        case 8:
            snprintf(buffer, buffer_size, "%04zx: %-16s 0x%llx", offset, info->name,
                     (unsigned long long)read_u32(operands) |
                         ((unsigned long long)read_u32(operands + 4) << 32));
            break;
        default:
            snprintf(buffer, buffer_size, "%04zx: %-16s [%d bytes]", offset, info->name,
                     info->operand_size);
    }

    return 1 + info->operand_size;
}

void bc_disassemble_function(const BCModule* module, uint32_t func_idx,
                             void (*print_fn)(const char* line, void* ctx), void* ctx) {
    if (!module || !print_fn) {
        return;
    }

    const BCFuncDef* func = bc_func_get(module, func_idx);
    if (!func) {
        return;
    }

    char buffer[256];

    // Print function header
    const BCConstant* name_const = bc_const_get(module, func->name_idx);
    const char* name = name_const ? bc_const_get_string(module, name_const) : "?";

    snprintf(buffer, sizeof(buffer), "; Function %s (args=%d, locals=%d, stack=%d)", name,
             func->param_count, func->max_locals, func->max_stack);
    print_fn(buffer, ctx);

    // Disassemble code
    size_t pc = func->code_offset;
    size_t const end = func->code_offset + func->code_size;

    while (pc < end && pc < module->code_size) {
        int const size = bc_disassemble_instruction(module->code, pc, buffer, sizeof(buffer));
        print_fn(buffer, ctx);
        pc += size;
    }

    print_fn("", ctx);  // Empty line after function
}

static void print_to_stdout(const char* line, void* ctx) {
    (void)ctx;
    printf("%s\n", line);
}

void bc_disassemble_module(const BCModule* module, void (*print_fn)(const char* line, void* ctx),
                           void* ctx) {
    if (!module || !print_fn) {
        return;
    }

    char buffer[256];

    // Print module header
    snprintf(buffer, sizeof(buffer), "; Module: %s", module->name);
    print_fn(buffer, ctx);
    snprintf(buffer, sizeof(buffer), "; Version: %d.%d.%d", module->header.version_major,
             module->header.version_minor, module->header.version_patch);
    print_fn(buffer, ctx);
    snprintf(buffer, sizeof(buffer), "; Constants: %zu, Functions: %zu", module->const_pool.count,
             module->func_table.count);
    print_fn(buffer, ctx);
    print_fn("", ctx);

    // Print constants
    print_fn("; Constants:", ctx);
    for (size_t i = 0; i < module->const_pool.count; i++) {
        const BCConstant* c = &module->const_pool.entries[i];
        switch (c->type) {
            case BC_TYPE_I32:
            case BC_TYPE_I64:
                snprintf(buffer, sizeof(buffer), ";   [%zu] int %lld", i, (long long)c->value.i64);
                break;
            case BC_TYPE_F64:
                snprintf(buffer, sizeof(buffer), ";   [%zu] float %g", i, c->value.f64);
                break;
            case BC_TYPE_STRING:
                snprintf(buffer, sizeof(buffer), ";   [%zu] string \"%s\"", i,
                         bc_const_get_string(module, c));
                break;
            default:
                snprintf(buffer, sizeof(buffer), ";   [%zu] type=%d", i, c->type);
        }
        print_fn(buffer, ctx);
    }
    print_fn("", ctx);

    // Print functions
    for (size_t i = 0; i < module->func_table.count; i++) {
        bc_disassemble_function(module, (uint32_t)i, print_fn, ctx);
    }
}

void bc_print_disassembly(const BCModule* module) {
    bc_disassemble_module(module, print_to_stdout, nullptr);
}

}  // namespace vj::codegen
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
