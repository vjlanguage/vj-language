#include <doctest/doctest.h>
#include "vj/ir.hpp"
#include "vj/type.hpp"
#include "utils/vj_alloc.hpp"
#include "vj/bytecode.hpp"
#include "vj/bytecode_impl.hpp"
#include "vj/bytecode_serial_impl.hpp"
#include "vj/types.hpp"
#include "vj/linker.hpp"
#include "codegen/call_type_graph.hpp"
#include "vj/bytecode_emitter_impl.hpp"
#include <initializer_list>
#include <algorithm>
#include <string>
#include <vector>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/mman.h>
#include <unistd.h>
#endif
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <cstdint>

TEST_CASE("module_create_destroy") {
    BCModule* mod = bc_module_create("test");
    REQUIRE((mod) != nullptr);
    REQUIRE(std::strcmp((bc_module_get_name(mod)), ("test")) == 0);
    bc_module_destroy(mod);
}

TEST_CASE("module_create_unnamed") {
    BCModule* mod = bc_module_create(nullptr);
    REQUIRE((mod) != nullptr);
    REQUIRE(std::strcmp((bc_module_get_name(mod)), ("unnamed")) == 0);
    bc_module_destroy(mod);
}

TEST_CASE("module_header_init") {
    BCModule* mod = bc_module_create("test");
    REQUIRE((mod->header.magic) == (BC_MAGIC));
    REQUIRE((mod->header.version_major) == (BC_VERSION_MAJOR));
    REQUIRE((mod->header.version_minor) == (BC_VERSION_MINOR));
    bc_module_destroy(mod);
}

// ============================================================================
// Constant Pool Tests
// ============================================================================

TEST_CASE("const_add_int") {
    BCModule* mod = bc_module_create("test");

    uint32_t const idx1 = bc_const_add_int(mod, 42);
    REQUIRE((idx1) == (0));

    uint32_t const idx2 = bc_const_add_int(mod, -100);
    REQUIRE((idx2) == (1));

    // Same value should return same index
    uint32_t const idx3 = bc_const_add_int(mod, 42);
    REQUIRE((idx3) == (0));

    const BCConstant* c = bc_const_get(mod, 0);
    REQUIRE((c) != nullptr);
    REQUIRE((c->value.i64) == (42));

    bc_module_destroy(mod);
}

TEST_CASE("const_add_float") {
    BCModule* mod = bc_module_create("test");

    uint32_t const idx1 = bc_const_add_float(mod, 3.14159);
    REQUIRE((idx1) == (0));

    uint32_t const idx2 = bc_const_add_float(mod, 2.71828);
    REQUIRE((idx2) == (1));

    // Same value should return same index
    uint32_t const idx3 = bc_const_add_float(mod, 3.14159);
    REQUIRE((idx3) == (0));

    const BCConstant* c = bc_const_get(mod, 0);
    REQUIRE((c) != nullptr);
    REQUIRE(static_cast<bool>(c->value.f64 > 3.14 && c->value.f64 < 3.15));

    bc_module_destroy(mod);
}

TEST_CASE("const_add_string") {
    BCModule* mod = bc_module_create("test");

    uint32_t const idx1 = bc_const_add_string(mod, "hello", 5);
    REQUIRE((idx1) == (0));

    uint32_t const idx2 = bc_const_add_string(mod, "world", 5);
    REQUIRE((idx2) == (1));

    // Same string should return same index
    uint32_t const idx3 = bc_const_add_string(mod, "hello", 5);
    REQUIRE((idx3) == (0));

    const BCConstant* c = bc_const_get(mod, 0);
    REQUIRE((c) != nullptr);
    REQUIRE((c->type) == (BC_TYPE_STRING));

    const char* str = bc_const_get_string(mod, c);
    REQUIRE((str) != nullptr);
    REQUIRE(std::strcmp((str), ("hello")) == 0);

    bc_module_destroy(mod);
}

TEST_CASE("const_add_long_type_descriptor") {
    BCModule* mod = bc_module_create("long-type-descriptor");
    REQUIRE((mod) != nullptr);

    const std::string descriptor =
        "struct_16_id_2452541732:routeRecords,count,routeCount,paramHandlers,"
        "directHandlers,directHandlerNames,asyncHandlers,routeMiddlewares,middleware,"
        "errorMiddleware,mountedRouters,exactRouteIndices,firstPatternRouteIndex,"
        "exactRouteIndex,nativeHandlers,routePatterns";
    const std::string expected = "type:10:" + descriptor;
    const uint32_t index =
        bc_const_add_type(mod, BC_TYPE_OBJECT, descriptor.c_str());
    REQUIRE((index) != (UINT32_MAX));
    const BCConstant* constant = bc_const_get(mod, index);
    REQUIRE((constant) != nullptr);
    REQUIRE((constant->type) == (BC_TYPE_STRING));
    REQUIRE((constant->value.string.length) == (expected.size()));
    REQUIRE((std::string(bc_const_get_string(mod, constant),
                          constant->value.string.length)) == (expected));

    bc_module_destroy(mod);
}

TEST_CASE("const_mixed_types") {
    BCModule* mod = bc_module_create("test");

    bc_const_add_int(mod, 42);
    bc_const_add_float(mod, 3.14);
    bc_const_add_string(mod, "test", 4);
    bc_const_add_int(mod, 100);

    REQUIRE((mod->const_pool.count) == (4));

    const BCConstant* c0 = bc_const_get(mod, 0);
    const BCConstant* c1 = bc_const_get(mod, 1);
    const BCConstant* c2 = bc_const_get(mod, 2);

    REQUIRE((c0->type) == (BC_TYPE_I32));
    REQUIRE((c1->type) == (BC_TYPE_F64));
    REQUIRE((c2->type) == (BC_TYPE_STRING));

    bc_module_destroy(mod);
}

// ============================================================================
// Function Table Tests
// ============================================================================

TEST_CASE("func_add") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name_idx = bc_const_add_string(mod, "add", 3);

    BCFuncDef const func = {.name_idx = name_idx,
                            .code_offset = 0,
                            .code_size = 10,
                            .max_stack = 4,
                            .max_locals = 2,
                            .param_count = 2,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};

    uint32_t const idx = bc_func_add(mod, &func);
    REQUIRE((idx) == (0));
    REQUIRE((mod->func_table.count) == (1));

    const BCFuncDef* f = bc_func_get(mod, 0);
    REQUIRE((f) != nullptr);
    REQUIRE((f->max_stack) == (4));
    REQUIRE((f->param_count) == (2));

    bc_module_destroy(mod);
}

TEST_CASE("func_find") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name1 = bc_const_add_string(mod, "foo", 3);
    uint32_t const name2 = bc_const_add_string(mod, "bar", 3);

    BCFuncDef const func1 = {.name_idx = name1, .code_offset = 0, .code_size = 0,
                             .max_stack = 0, .max_locals = 0, .param_count = 0,
                             .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    BCFuncDef const func2 = {.name_idx = name2, .code_offset = 0, .code_size = 0,
                             .max_stack = 0, .max_locals = 0, .param_count = 0,
                             .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};

    bc_func_add(mod, &func1);
    bc_func_add(mod, &func2);

    uint32_t const idx1 = bc_func_find(mod, "foo");
    uint32_t const idx2 = bc_func_find(mod, "bar");
    uint32_t const idx3 = bc_func_find(mod, "baz");

    REQUIRE((idx1) == (0));
    REQUIRE((idx2) == (1));
    REQUIRE((idx3) == (UINT32_MAX));

    bc_module_destroy(mod);
}

// ============================================================================
// Code Emission Tests
// ============================================================================

TEST_CASE("emit_op") {
    BCModule* mod = bc_module_create("test");

    bc_emit_op(mod, BC_NOP);
    bc_emit_op(mod, BC_POP);
    bc_emit_op(mod, BC_DUP);

    REQUIRE((mod->code_size) == (3));
    REQUIRE((mod->code[0]) == (BC_NOP));
    REQUIRE((mod->code[1]) == (BC_POP));
    REQUIRE((mod->code[2]) == (BC_DUP));

    bc_module_destroy(mod);
}

TEST_CASE("emit_op_u8") {
    BCModule* mod = bc_module_create("test");

    bc_emit_op_u8(mod, BC_LOAD_LOCAL, 5);
    bc_emit_op_u8(mod, BC_CONST_I8, 42);

    REQUIRE((mod->code_size) == (4));
    REQUIRE((mod->code[0]) == (BC_LOAD_LOCAL));
    REQUIRE((mod->code[1]) == (5));
    REQUIRE((mod->code[2]) == (BC_CONST_I8));
    REQUIRE((mod->code[3]) == (42));

    bc_module_destroy(mod);
}

TEST_CASE("emit_op_u16") {
    BCModule* mod = bc_module_create("test");

    bc_emit_op_u16(mod, BC_CONST_I16, 0x1234);

    REQUIRE((mod->code_size) == (3));
    REQUIRE((mod->code[0]) == (BC_CONST_I16));
    REQUIRE((mod->code[1]) == (0x34));  // Little-endian low byte
    REQUIRE((mod->code[2]) == (0x12));  // Little-endian high byte

    bc_module_destroy(mod);
}

TEST_CASE("emit_op_u32") {
    BCModule* mod = bc_module_create("test");

    bc_emit_op_u32(mod, BC_CONST_I32, 0x12345678);

    REQUIRE((mod->code_size) == (5));
    REQUIRE((mod->code[0]) == (BC_CONST_I32));
    REQUIRE((mod->code[1]) == (0x78));
    REQUIRE((mod->code[2]) == (0x56));
    REQUIRE((mod->code[3]) == (0x34));
    REQUIRE((mod->code[4]) == (0x12));

    bc_module_destroy(mod);
}

TEST_CASE("emit_patch") {
    BCModule* mod = bc_module_create("test");

    bc_emit_op(mod, BC_JUMP);
    uint32_t const patch_pos = bc_get_code_pos(mod);
    bc_emit_op_u16(mod, BC_NOP, 0);  // Placeholder

    // Emit some more code
    bc_emit_op(mod, BC_NOP);
    bc_emit_op(mod, BC_NOP);

    // Patch the jump offset
    bc_patch_u16(mod, patch_pos, 0xABCD);

    REQUIRE((mod->code[patch_pos]) == (0xCD));
    REQUIRE((mod->code[patch_pos + 1]) == (0xAB));

    bc_module_destroy(mod);
}

TEST_CASE("emit_unused_call_result_pop") {
    IRModule* module = ir_module_create("test");
    REQUIRE((module) != nullptr);

    IRType* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType* callee_type = ir_type_create_function(void_type, nullptr, 0);
    IRFunction* callee = ir_function_create(module, "callee", callee_type);
    REQUIRE((callee) != nullptr);
    IRBasicBlock* callee_entry = ir_block_create(callee, "entry");
    REQUIRE((callee_entry) != nullptr);
    callee->entry_block = callee_entry;

    IRInstruction* callee_ret = ir_inst_create(IR_RET_VOID, nullptr);
    REQUIRE((callee_ret) != nullptr);
    ir_block_append_inst(callee_entry, callee_ret);

    IRType* main_type = ir_type_create_function(void_type, nullptr, 0);
    IRFunction* main_func = ir_function_create(module, "main", main_type);
    REQUIRE((main_func) != nullptr);
    IRBasicBlock* main_entry = ir_block_create(main_func, "entry");
    REQUIRE((main_entry) != nullptr);
    main_func->entry_block = main_entry;

    IRValue* callee_ref = ir_value_create_register(callee_type, "callee");
    REQUIRE((callee_ref) != nullptr);
    callee_ref->kind = IR_VALUE_FUNCTION;

    IRInstruction* call = ir_inst_create(IR_CALL, nullptr);
    REQUIRE((call) != nullptr);
    call->call.function = callee_ref;
    call->call.arg_count = 0;
    call->call.args = nullptr;
    ir_block_append_inst(main_entry, call);

    IRInstruction* main_ret = ir_inst_create(IR_RET_VOID, nullptr);
    REQUIRE((main_ret) != nullptr);
    ir_block_append_inst(main_entry, main_ret);

    BCModule* bc_module = bc_emit_module(module);
    REQUIRE((bc_module) != nullptr);

    bool found_call_pop = false;
    for (size_t i = 0; i + 6 < bc_module->code_size; i++) {
        if (bc_module->code[i] == BC_CALL_W) {
            uint32_t const function_index =
                (uint32_t)bc_module->code[i + 1] |
                ((uint32_t)bc_module->code[i + 2] << 8) |
                ((uint32_t)bc_module->code[i + 3] << 16) |
                ((uint32_t)bc_module->code[i + 4] << 24);
            REQUIRE((function_index) == (bc_func_find(bc_module, "callee")));
            REQUIRE((bc_module->code[i + 5]) == (0));
            REQUIRE((bc_module->code[i + 6]) == (BC_POP));
            found_call_pop = true;
            break;
        }
    }

    REQUIRE(static_cast<bool>(found_call_pop));

    bc_module_destroy(bc_module);
    ir_module_destroy(module);
}

TEST_CASE("emit_interface_call_payload") {
    IRModule* module = ir_module_create("interface_call");
    REQUIRE((module) != nullptr);

    IRType* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType* main_type = ir_type_create_function(void_type, nullptr, 0);
    IRFunction* main_func = ir_function_create(module, "main", main_type);
    REQUIRE((main_func) != nullptr);
    IRBasicBlock* entry = ir_block_create(main_func, "entry");
    REQUIRE((entry) != nullptr);
    main_func->entry_block = entry;

    IRInstruction* call = ir_inst_create(IR_CALL_INTERFACE, nullptr);
    REQUIRE((call) != nullptr);
    call->interface_call.interface_id = ir_value_create_const_int(42, IR_TYPE_I32);
    call->interface_call.receiver = ir_value_create_const_ptr(nullptr);
    call->interface_call.method_index = ir_value_create_const_int(3, IR_TYPE_I32);
    call->interface_call.args = nullptr;
    call->interface_call.arg_count = 0;
    ir_block_append_inst(entry, call);

    IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
    ir_block_append_inst(entry, ret);
    BCModule* bytecode = bc_emit_module(module);
    REQUIRE((bytecode) != nullptr);

    bool found = false;
    for (size_t i = 0; i + 5 < bytecode->code_size; i++) {
        if (bytecode->code[i] == BC_CALL_INTERFACE) {
            REQUIRE((bytecode->code[i + 1]) == (42));
            REQUIRE((bytecode->code[i + 2]) == (0));
            REQUIRE((bytecode->code[i + 3]) == (3));
            REQUIRE((bytecode->code[i + 4]) == (0));
            REQUIRE((bytecode->code[i + 5]) == (0));
            found = true;
            break;
        }
    }
    REQUIRE(static_cast<bool>(found));

    bc_module_destroy(bytecode);
    ir_module_destroy(module);
}

// ============================================================================
// Instruction Info Tests
// ============================================================================

TEST_CASE("opcode_name") {
    REQUIRE(std::strcmp((bc_opcode_name(BC_NOP)), ("nop")) == 0);
    REQUIRE(std::strcmp((bc_opcode_name(BC_POP)), ("pop")) == 0);
    REQUIRE(std::strcmp((bc_opcode_name(BC_I_ADD)), ("i_add")) == 0);
    REQUIRE(std::strcmp((bc_opcode_name(BC_RETURN)), ("return")) == 0);
}

TEST_CASE("opcode_stack_effect") {
    REQUIRE((bc_opcode_stack_effect(BC_NOP)) == (0));
    REQUIRE((bc_opcode_stack_effect(BC_POP)) == (-1));
    REQUIRE((bc_opcode_stack_effect(BC_DUP)) == (1));
    REQUIRE((bc_opcode_stack_effect(BC_I_ADD)) == (-1));  // [a,b] -> [c]
    REQUIRE((bc_opcode_stack_effect(BC_CONST_NULL)) == (1));
}

TEST_CASE("opcode_operand_size") {
    REQUIRE((bc_opcode_operand_size(BC_NOP)) == (0));
    REQUIRE((bc_opcode_operand_size(BC_CONST_I8)) == (1));
    REQUIRE((bc_opcode_operand_size(BC_CONST_I16)) == (2));
    REQUIRE((bc_opcode_operand_size(BC_CONST_I32)) == (4));
    REQUIRE((bc_opcode_operand_size(BC_JUMP)) == (2));
    REQUIRE((bc_opcode_operand_size(BC_CALL)) == (1));
    REQUIRE((bc_opcode_operand_size(BC_CALL_W)) == (5));
    REQUIRE((bc_opcode_operand_size(BC_VARIANT_NEW)) == (5));
    REQUIRE((bc_opcode_stack_effect(BC_VARIANT_NEW)) == (-128));
}

TEST_CASE("instruction_info_flags") {
    const BCInstructionInfo* info;

    info = bc_get_instruction_info(BC_JUMP);
    REQUIRE((info) != nullptr);
    REQUIRE(static_cast<bool>(info->flags & BC_INST_FLAG_BRANCH));

    info = bc_get_instruction_info(BC_CALL);
    REQUIRE((info) != nullptr);
    REQUIRE(static_cast<bool>(info->flags & BC_INST_FLAG_CALL));

    info = bc_get_instruction_info(BC_RETURN);
    REQUIRE((info) != nullptr);
    REQUIRE(static_cast<bool>(info->flags & BC_INST_FLAG_RETURN));
}

// ============================================================================
// Serialization Tests
// ============================================================================

TEST_CASE("serialize_empty_module") {
    BCModule* mod = bc_module_create("empty");

    size_t size;
    uint8_t* data = bc_serialize(mod, &size);
    REQUIRE((data) != nullptr);
    REQUIRE(static_cast<bool>(size >= 16));  // At least header size

    // Check magic number
    uint32_t const magic = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
    REQUIRE((magic) == (BC_MAGIC));

    free(data);
    bc_module_destroy(mod);
}

TEST_CASE("call_constraints_survive_profiles_and_aliases") {
    REQUIRE(static_cast<bool>(vj::codegen::bc_emit_call_contracts_impl(nullptr) == nullptr));
    for (BCMetadataProfile profile : {BC_METADATA_PROFILE_MINIMAL,
                                      BC_METADATA_PROFILE_STANDARD, BC_METADATA_PROFILE_FULL}) {
        IRModule* ir = ir_module_create("call_contract");
        IRType* string_type = ir_type_create_primitive(IR_TYPE_STRING);
        IRType* parameters[] = {string_type};
        IRFunction* function = ir_function_create(ir, "acceptText",
            ir_type_create_function(ir_type_create_primitive(IR_TYPE_VOID), parameters, 1));
        ir_function_add_param(function, ir_value_create_register(string_type, "value"));
        IRInstruction* ret = ir_inst_create(IR_RET_VOID, nullptr);
        ret->debug_loc.file = __FILE__;
        ir_block_append_inst(ir_block_create(function, "entry"), ret);
        BCModule* module = bc_emit_module_with_metadata_profile(ir, profile);
        REQUIRE((module) != nullptr);
        BCModule* metadata = vj::codegen::bc_emit_call_contracts_impl(ir);
        REQUIRE((metadata) != nullptr);
        REQUIRE((metadata->code_size) == (0));
        REQUIRE((metadata->debug_count) == (0));
        REQUIRE(static_cast<bool>(bc_metadata_validate(metadata->metadata, metadata->metadata_size)));
        REQUIRE((metadata->call_type_graph_count) == (1));
        REQUIRE((metadata->call_type_graphs[0].size) == (module->call_type_graphs[0].size));
        REQUIRE((memcmp(metadata->call_type_graphs[0].data, module->call_type_graphs[0].data,
                         module->call_type_graphs[0].size)) == (0));
        const BCFuncDef* metadata_definition = bc_func_get(metadata, 0);
        REQUIRE((metadata_definition) != nullptr);
        REQUIRE(static_cast<bool>(metadata_definition->has_call_contract));
        REQUIRE((metadata_definition->constraint_count) == (1));
        REQUIRE((metadata_definition->constraint_owner_identity) == (module->func_table.functions[0].constraint_owner_identity));
        REQUIRE((metadata_definition->parameter_constraints[0].type_id) == (module->func_table.functions[0].parameter_constraints[0].type_id));
        REQUIRE((metadata_definition->parameter_constraints[0].kind) == (VJ_TYPE_STRING));
        bc_module_destroy(metadata);
        const BCFuncDef* definition = bc_func_get(module, 0);
        REQUIRE(static_cast<bool>(definition->has_call_contract));
        REQUIRE((definition->constraint_count) == (1));
        REQUIRE((definition->parameter_constraints[0].kind) == (VJ_TYPE_STRING));
        REQUIRE((module->call_type_graph_count) == (1));
        REQUIRE((definition->constraint_owner_identity) == (module->call_type_graphs[0].identity));
        REQUIRE((bc_metadata_profile(module->call_type_graphs[0].data,
                                      module->call_type_graphs[0].size)) == (BC_METADATA_PROFILE_STANDARD));
        REQUIRE((definition->constraint_owner_identity) != (0));
        const uint64_t owner = definition->constraint_owner_identity;
        const uint32_t id = definition->parameter_constraints[0].type_id;
        // Alias directly from the table; exercise both deep copy and growth.
        for (int alias = 0; alias < 20; ++alias) {
            REQUIRE((bc_func_add(module, bc_func_get(module, 0))) != (UINT32_MAX));
        }
        REQUIRE((module->func_table.functions[0].parameter_constraints) != (module->func_table.functions[20].parameter_constraints));
        size_t size = 0;
        uint8_t* bytes = bc_serialize(module, &size);
        REQUIRE((bytes) != nullptr);
        BCModule* restored = bc_deserialize(bytes, size);
        REQUIRE((restored) != nullptr);
        REQUIRE((restored->call_type_graph_count) == (1));
        REQUIRE((restored->call_type_graphs[0].identity) == (owner));
        REQUIRE(static_cast<bool>(bc_metadata_validate(restored->call_type_graphs[0].data,
                                    restored->call_type_graphs[0].size)));
#if defined(__unix__) || defined(__APPLE__)
        char mapped_path[] = "/tmp/vj-call-contract-XXXXXX";
        const int descriptor = mkstemp(mapped_path);
        REQUIRE(static_cast<bool>(descriptor >= 0));
        close(descriptor);
        REQUIRE(static_cast<bool>(bc_write_file(module, mapped_path)));
        BCModule* mapped = bc_read_file(mapped_path);
        REQUIRE((mapped) != nullptr);
        REQUIRE((mapped->backing_mapping) != nullptr);
        REQUIRE((unlink(mapped_path)) == (0));
        REQUIRE((mapped->func_table.functions[20].parameter_constraints[0].kind) == (VJ_TYPE_STRING));
        REQUIRE((mapped->func_table.functions[20].constraint_owner_identity) == (owner));
        REQUIRE(static_cast<bool>(mapped->call_type_graph_count == 1));
        const uintptr_t mapped_base = reinterpret_cast<uintptr_t>(mapped->backing_mapping);
        const uintptr_t mapped_graph = reinterpret_cast<uintptr_t>(
            mapped->call_type_graphs[0].data);
        REQUIRE(static_cast<bool>(mapped_graph >= mapped_base));
        REQUIRE(static_cast<bool>(mapped_graph - mapped_base < mapped->backing_mapping_size));
        bc_module_destroy(mapped);
#endif
        // The previous format cannot silently load without invocation data.
        bytes[5] = BC_VERSION_MINOR - 1;
        REQUIRE((bc_deserialize(bytes, size)) == nullptr);
        module->func_table.functions[0].constraint_count = 2;
        size_t invalid_size = 0;
        REQUIRE((bc_serialize(module, &invalid_size)) == nullptr);
        REQUIRE((bc_func_add(module, &module->func_table.functions[0])) == (UINT32_MAX));
        module->func_table.functions[0].constraint_count = 1;
        bc_module_destroy(module);
        ir_module_destroy(ir);
        free(bytes);
        for (size_t index = 0; index < restored->func_table.count; ++index) {
            const BCFuncDef* copy = bc_func_get(restored, index);
            REQUIRE(static_cast<bool>(copy->has_call_contract));
            REQUIRE((copy->constraint_count) == (1));
            REQUIRE((copy->constraint_owner_identity) == (owner));
            REQUIRE((copy->parameter_constraints[0].kind) == (VJ_TYPE_STRING));
            REQUIRE((copy->parameter_constraints[0].type_id) == (id));
        }
        bc_module_destroy(restored);
    }
}

TEST_CASE("minimal_call_graph_retains_array_element_identity") {
    IRModule* ir = ir_module_create("minimal_array_contract");
    IRType* text = ir_type_create_primitive(IR_TYPE_STRING);
    IRType* array = ir_type_create_array(text, 0);
    ir->types = static_cast<IRType**>(calloc(2, sizeof(IRType*)));
    ir->types[0] = text;
    ir->types[1] = array;
    ir->type_count = 2;
    IRType* parameters[] = {array};
    IRFunction* function = ir_function_create(ir, "acceptArray",
        ir_type_create_function(ir_type_create_primitive(IR_TYPE_VOID), parameters, 1));
    ir_function_add_param(function, ir_value_create_register(array, "value"));
    ir_block_append_inst(ir_block_create(function, "entry"), ir_inst_create(IR_RET_VOID, nullptr));
    BCModule* module = bc_emit_module_with_metadata_profile(ir, BC_METADATA_PROFILE_MINIMAL);
    REQUIRE((module) != nullptr);
    BCModule* contracts = vj::codegen::bc_emit_call_contracts_impl(ir);
    REQUIRE((contracts) != nullptr);
    REQUIRE((contracts->code_size) == (0));
    REQUIRE((contracts->call_type_graph_count) == (1));
    REQUIRE((contracts->func_table.functions[0].parameter_constraints[0].type_id) == (2));
    REQUIRE((contracts->func_table.functions[0].parameter_constraints[0].kind) == (VJ_TYPE_ARRAY));
    REQUIRE((module->metadata_profile) == (BC_METADATA_PROFILE_MINIMAL));
    REQUIRE((module->call_type_graph_count) == (1));
    REQUIRE((module->func_table.functions[0].parameter_constraints[0].type_id) == (2));
    size_t size = 0;
    uint8_t* bytes = bc_serialize(module, &size);
    BCModule* restored = bc_deserialize(bytes, size);
    REQUIRE((restored) != nullptr);
    bc_module_destroy(module);
    ir_module_destroy(ir);
    free(bytes);
    const BCCallTypeGraph& graph = restored->call_type_graphs[0];
    // The native-oriented contract payload owns its graph after source IR release.
    REQUIRE((contracts->call_type_graphs[0].size) == (graph.size));
    REQUIRE((memcmp(contracts->call_type_graphs[0].data, graph.data, graph.size)) == (0));
    bc_module_destroy(contracts);
    // Locate the canonical array node's name; in this schema its ID and kind
    // precede the length-prefixed name, and its element edge follows it.
    const uint8_t array_name[] = {5, 0, 0, 0, 'a', 'r', 'r', 'a', 'y'};
    const uint8_t* prefix = std::search(graph.data, graph.data + graph.size,
        array_name, array_name + sizeof(array_name));
    REQUIRE(static_cast<bool>(prefix != graph.data + graph.size));
    const uint8_t* name = prefix + 4;
    const size_t name_offset = static_cast<size_t>(name - graph.data);
    REQUIRE(static_cast<bool>(name_offset >= 13 && name_offset + 21 <= graph.size));
    const size_t corrupt_offsets[] = {
        name_offset + 5, name_offset + 9, name_offset + 13, name_offset + 17,
        name_offset - 13, name_offset - 13, name_offset - 9};
    const uint8_t corrupt_values[] = {255, 255, 255, 255, 1, 0, VJ_TYPE_COUNT};
    for (size_t mutation = 0; mutation < sizeof(corrupt_values); ++mutation) {
        std::vector<uint8_t> bad(graph.data, graph.data + graph.size);
        bad[corrupt_offsets[mutation]] = corrupt_values[mutation];
        uint64_t identity = 1469598103934665603ULL;
        for (size_t byte = 0; byte < bad.size(); ++byte) {
            if (byte >= 12 && byte < 20) continue;
            identity = (identity ^ bad[byte]) * 1099511628211ULL;
        }
        for (size_t byte = 0; byte < 8; ++byte) bad[12 + byte] = identity >> (8 * byte);
        REQUIRE(static_cast<bool>(!bc_metadata_validate(bad.data(), bad.size())));
        BCModule* rejected = bc_module_create("invalid_graph");
        REQUIRE((rejected) != nullptr);
        REQUIRE(static_cast<bool>(!vj::codegen::append_call_type_graph(rejected, bad.data(), bad.size())));
        REQUIRE((rejected->call_type_graph_count) == (0));
        bc_module_destroy(rejected);
    }
    REQUIRE(static_cast<bool>(vj_metadata_register_artifact(graph.data, graph.size)));
    const VjFunctionInfo* callable = vj_function_find_by_artifact(graph.identity, 1);
    REQUIRE((callable) != nullptr);
    const VjFunctionParameterInfo* parameter = vj_function_parameter(callable, 0);
    REQUIRE((parameter) != nullptr);
    const VjTypeInfo* array_type = vj_type_get(parameter->type_id);
    REQUIRE((array_type) != nullptr);
    REQUIRE((array_type->kind) == (VJ_TYPE_ARRAY));
    const VjTypeInfo* element = array_type->element;
    REQUIRE((element) != nullptr);
    REQUIRE((element->kind) == (VJ_TYPE_STRING));
    bc_module_destroy(restored);
}

TEST_CASE("metadata_distinguishes_same_name_declarations") {
    Type left{};
    Type right{};
    left.kind = right.kind = TypeKind::TYPE_STRUCT;
    left.as.structure.name = right.as.structure.name = "Response";
    left.as.structure.name_length = right.as.structure.name_length = 8;
    left.as.structure.defining_module_path = "/source/left.vj";
    right.as.structure.defining_module_path = "/source/right.vj";
    left.as.structure.declaration_offset = right.as.structure.declaration_offset = 11;
    left.as.structure.has_declaration_offset = true;
    right.as.structure.has_declaration_offset = true;
    Type imported_right = right;

    IRModule* ir = ir_module_create("nominal-metadata");
    REQUIRE((ir) != nullptr);
    IRType* first = ir_type_create_primitive(IR_TYPE_STRUCT);
    IRType* second = ir_type_create_primitive(IR_TYPE_STRUCT);
    IRType* wrapper = ir_type_create_primitive(IR_TYPE_STRUCT);
    REQUIRE((first) != nullptr);
    REQUIRE((second) != nullptr);
    REQUIRE((wrapper) != nullptr);
    first->name = vj_heap_strdup("Response");
    second->name = vj_heap_strdup("Response");
    wrapper->name = vj_heap_strdup("Response");
    REQUIRE(static_cast<bool>(first->name && second->name && wrapper->name));
    first->name_length = second->name_length = wrapper->name_length = 8;
    first->semantic_type = &left;
    second->semantic_type = &right;
    wrapper->semantic_type = &imported_right;
    first->defining_module_path = vj_heap_strdup("/source/left.vj");
    second->defining_module_path = vj_heap_strdup("/source/right.vj");
    REQUIRE(static_cast<bool>(first->defining_module_path && second->defining_module_path));
    first->declaration_offset = second->declaration_offset = 11;
    first->has_declaration_offset = second->has_declaration_offset = true;
    ir->types = static_cast<IRType**>(vj_heap_calloc(2, sizeof(IRType*)));
    REQUIRE((ir->types) != nullptr);
    ir->types[0] = first;
    ir->types[1] = second;
    ir->type_count = 2;
    IRType* parameters[] = {wrapper};
    IRFunction* function = ir_function_create(
        ir, "acceptResponse", ir_type_create_function(
            ir_type_create_primitive(IR_TYPE_VOID), parameters, 1));
    REQUIRE((function) != nullptr);
    ir_function_add_param(function, ir_value_create_register(wrapper, "value"));
    ir_block_append_inst(ir_block_create(function, "entry"),
                         ir_inst_create(IR_RET_VOID, nullptr));
    BCModule* module = bc_emit_module_with_metadata_profile(
        ir, BC_METADATA_PROFILE_MINIMAL);
    REQUIRE((module) != nullptr);
    REQUIRE((module->func_table.count) == (1));
    REQUIRE(static_cast<bool>(module->func_table.functions[0].has_call_contract));
    REQUIRE((module->func_table.functions[0].parameter_constraints[0].type_id) == (2));
    bc_module_destroy(module);
    BCModule* reflected = bc_emit_module_with_metadata_profile(
        ir, BC_METADATA_PROFILE_STANDARD);
    REQUIRE((reflected) != nullptr);
    REQUIRE(static_cast<bool>(bc_metadata_validate(reflected->metadata, reflected->metadata_size)));
    std::vector<vj::codegen::BCMetadataTypeOriginView> origins;
    REQUIRE(static_cast<bool>(vj::codegen::bc_metadata_visit_type_origins_impl(
        reflected->call_type_graphs[0].data, reflected->call_type_graphs[0].size,
        [](const vj::codegen::BCMetadataTypeOriginView& origin, void* context) {
            static_cast<std::vector<vj::codegen::BCMetadataTypeOriginView>*>(context)
                ->push_back(origin);
            return true;
        }, &origins)));
    REQUIRE((origins.size()) == (2));
    REQUIRE((origins[0].defining_module_path) == ("/source/left.vj"));
    REQUIRE((origins[1].defining_module_path) == ("/source/right.vj"));
    REQUIRE((origins[0].declaration_offset) == (11));
    REQUIRE((origins[1].declaration_offset) == (11));
    const uint32_t schema = bc_const_add_string(reflected, "struct_0", 8);
    REQUIRE((schema) != (UINT32_MAX));
    const uint64_t graph_identity = reflected->call_type_graphs[0].identity;
    const uint32_t left_reference = vj::codegen::bc_const_add_nominal_object_impl(
        reflected, graph_identity, 1, schema);
    const uint32_t right_reference = vj::codegen::bc_const_add_nominal_object_impl(
        reflected, graph_identity, 2, schema);
    REQUIRE((left_reference) != (UINT32_MAX));
    REQUIRE((right_reference) != (UINT32_MAX));
    REQUIRE((left_reference) != (right_reference));
    REQUIRE((vj::codegen::bc_const_add_nominal_object_impl(
                  reflected, graph_identity, 1, schema)) == (left_reference));
    REQUIRE((vj::codegen::bc_const_add_nominal_object_impl(
                  reflected, graph_identity, 3, schema)) == (UINT32_MAX));
    reflected->const_pool.entries[right_reference].value.nominal_object.local_type_id = 3;
    size_t invalid_reference_size = 0;
    REQUIRE((bc_serialize(reflected, &invalid_reference_size)) == nullptr);
    reflected->const_pool.entries[right_reference].value.nominal_object.local_type_id = 2;
    std::vector<uint8_t> invalid_origin(reflected->metadata,
                                        reflected->metadata + reflected->metadata_size);
    const char* origin_text = "/source/right.vj";
    const size_t origin_length = strlen(origin_text);
    auto origin = std::search(invalid_origin.begin(), invalid_origin.end(),
                              origin_text, origin_text + origin_length);
    REQUIRE(static_cast<bool>(origin != invalid_origin.end()));
    REQUIRE(static_cast<bool>(origin + origin_length + 1 < invalid_origin.end()));
    const size_t flag_offset = static_cast<size_t>(origin - invalid_origin.begin()) +
                               origin_length;
    auto seal = [](std::vector<uint8_t>* bytes) {
        uint64_t identity = 1469598103934665603ULL;
        for (size_t index = 0; index < bytes->size(); ++index) {
            if (index >= 12 && index < 20) continue;
            identity = (identity ^ (*bytes)[index]) * 1099511628211ULL;
        }
        for (size_t index = 0; index < 8; ++index) {
            (*bytes)[12 + index] = identity >> (8 * index);
        }
    };
    invalid_origin[flag_offset] = 2; // Offset-presence flag is binary.
    seal(&invalid_origin);
    REQUIRE(static_cast<bool>(!bc_metadata_validate(invalid_origin.data(), invalid_origin.size())));
    invalid_origin.assign(reflected->metadata,
                          reflected->metadata + reflected->metadata_size);
    invalid_origin[flag_offset] = 0;
    for (size_t index = 1; index <= 8; ++index) {
        invalid_origin[flag_offset + index] = 0;
    }
    seal(&invalid_origin);
    REQUIRE(static_cast<bool>(!bc_metadata_validate(invalid_origin.data(), invalid_origin.size())));
    REQUIRE(static_cast<bool>(vj_metadata_register_artifact(reflected->metadata, reflected->metadata_size)));
    const VjFunctionInfo* callable = vj_function_find_by_artifact(
        reflected->metadata_identity, 1);
    REQUIRE((callable) != nullptr);
    const VjFunctionParameterInfo* parameter = vj_function_parameter(callable, 0);
    REQUIRE((parameter) != nullptr);
    const VjTypeInfo* descriptor = vj_type_get(parameter->type_id);
    REQUIRE((descriptor) != nullptr);
    REQUIRE((descriptor->defining_module_path) != nullptr);
    REQUIRE((strcmp(descriptor->defining_module_path, "/source/right.vj")) == (0));
    REQUIRE(static_cast<bool>(descriptor->has_declaration_offset));
    REQUIRE((descriptor->declaration_offset) == (11));
    size_t image_size = 0;
    uint8_t* image = bc_serialize_startup_image(reflected, &image_size);
    REQUIRE((image) != nullptr);
    BCModule* restored_image = bc_deserialize(image, image_size);
    REQUIRE((restored_image) != nullptr);
    REQUIRE((restored_image->call_type_graph_count) == (1));
    REQUIRE((restored_image->call_type_graphs[0].size) == (reflected->call_type_graphs[0].size));
    REQUIRE((memcmp(restored_image->call_type_graphs[0].data,
                     reflected->call_type_graphs[0].data,
                     reflected->call_type_graphs[0].size)) == (0));
    REQUIRE((restored_image->const_pool.entries[left_reference].type) == (BC_TYPE_NOMINAL_OBJECT));
    REQUIRE((restored_image->const_pool.entries[left_reference]
                  .value.nominal_object.graph_identity) == (graph_identity));
    REQUIRE((restored_image->const_pool.entries[left_reference]
                  .value.nominal_object.local_type_id) == (1));
    REQUIRE((restored_image->const_pool.entries[right_reference]
                  .value.nominal_object.local_type_id) == (2));
    bc_module_destroy(restored_image);
    vj_heap_free(image);
    bc_module_destroy(reflected);
    second->has_declaration_offset = false;
    REQUIRE((bc_emit_module_with_metadata_profile(
        ir, BC_METADATA_PROFILE_STANDARD)) == nullptr);
    second->has_declaration_offset = true;
    ir_module_destroy(ir);
}

TEST_CASE("metadata_rejects_dangling_nested_type_references") {
    // Hand-built schema fixture: interface, generic struct, and enum payload
    // form forward and cyclic references. This exercises the real loader, not
    // the emitter's ability to reproduce its own representation.
    for (auto profile : {BC_METADATA_PROFILE_STANDARD, BC_METADATA_PROFILE_FULL}) {
        std::vector<uint8_t> data;
        std::vector<size_t> references;
        auto u32 = [&](uint32_t value) {
            for (unsigned byte = 0; byte < 4; ++byte) data.push_back(value >> (8 * byte));
        };
        auto str = [&](const char* value) {
            const size_t size = strlen(value);
            u32(static_cast<uint32_t>(size));
            data.insert(data.end(), value, value + size);
        };
        auto ref = [&](uint32_t value) { references.push_back(data.size()); u32(value); };
        auto zeros = [&](unsigned count) { for (unsigned i = 0; i < count; ++i) u32(0); };
        auto seal = [](std::vector<uint8_t>& bytes) {
            uint64_t hash = 1469598103934665603ULL;
            for (size_t i = 0; i < bytes.size(); ++i) {
                if (i < 12 || i >= 20) hash = (hash ^ bytes[i]) * 1099511628211ULL;
            }
            for (unsigned i = 0; i < 8; ++i) bytes[12 + i] = hash >> (8 * i);
        };
        u32(BC_METADATA_MAGIC); u32(BC_METADATA_VERSION);
        u32(profile); zeros(2); // profile/reserved and identity
        u32(3); u32(1); u32(1);
        str("nestedReferences");
        for (uint32_t id = 1; id <= 3; ++id) {
            u32(id);
            data.push_back(id == 1 ? VJ_TYPE_INTERFACE : id == 2 ? VJ_TYPE_STRUCT : VJ_TYPE_ENUM);
            u32(0); str(id == 1 ? "Base" : id == 2 ? "Node" : "Link");
            str(""); data.push_back(0); zeros(2); // absent declaration origin
            zeros(4); // derived edges
            u32(id == 2 ? 1 : 0);
            if (id == 2) ref(1); // ordered parent edge
            if (profile == BC_METADATA_PROFILE_FULL) zeros(6);
            u32(id == 2 ? 1 : 0);
            if (id == 2) {
                str("next"); ref(3); u32(VJ_TYPEFIELD_READABLE);
                if (profile == BC_METADATA_PROFILE_FULL) {
                    str(""); data.push_back(VJ_FIELD_DEFAULT_NONE); zeros(4);
                }
            }
            u32(0); // methods
            u32(id == 2 ? 1 : 0);
            if (id == 2) { str("T"); ref(1); ref(2); }
            u32(id == 2 ? 1 : 0);
            if (id == 2) ref(2); // applied argument
            u32(id == 3 ? 1 : 0);
            if (id == 3) { str("Some"); u32(1); ref(2); u32(0); }
            if (profile == BC_METADATA_PROFILE_FULL) str("");
        }
        u32(1); u32(VJ_FUNCTION_REFLECTABLE); data.push_back(VJ_METADATA_PUBLIC);
        str("visit"); str("Node"); ref(2);
        if (profile == BC_METADATA_PROFILE_FULL) zeros(6);
        u32(1); str("node"); ref(2); u32(0); data.push_back(VJ_FUNCTION_DEFAULT_NONE);
        if (profile == BC_METADATA_PROFILE_FULL) {
            zeros(4); u32(1); str("captured"); ref(3); str("");
        }
        str("Node"); data.push_back(VJ_MODULE_EXPORT_TYPE); ref(2); u32(0);
        str(""); str(""); str("");
        if (profile == BC_METADATA_PROFILE_FULL) {
            str(""); zeros(3); str(""); // source, empty snapshot, identity, owner
            u32(1); u32(1); u32(0); u32(1); // debug function and one local
            str("node"); u32(0); ref(2); zeros(2); // slot/type index, type ID, span
        }
        seal(data);
        REQUIRE(static_cast<bool>(bc_metadata_validate(data.data(), data.size())));
        REQUIRE((references.size()) == (profile == BC_METADATA_PROFILE_FULL ? 11 : 9));
        for (size_t offset : references) {
            std::vector<uint8_t> bad = data;
            bad[offset] = 4; // all three declared IDs exist; ID 4 does not
            seal(bad);
            REQUIRE(static_cast<bool>(!bc_metadata_validate(bad.data(), bad.size())));
            bad[offset] = 0; // unresolved is legal, unlike a dangling nonzero ID
            seal(bad);
            REQUIRE(static_cast<bool>(bc_metadata_validate(bad.data(), bad.size())));
        }
    }
}

TEST_CASE("deserialize_malformed_call_constraints") {
    BCModule* module = bc_module_create("malformed-contract");
    IRModule* graph_ir = ir_module_create("malformed-contract-graph");
    BCModule* graph_source = bc_emit_module_with_metadata_profile(graph_ir, BC_METADATA_PROFILE_MINIMAL);
    REQUIRE((graph_source) != nullptr);
    const BCCallTypeGraph& graph = graph_source->call_type_graphs[0];
    REQUIRE(static_cast<bool>(vj::codegen::append_call_type_graph(module, graph.data, graph.size)));
    const uint64_t owner = graph.identity;
    bc_module_destroy(graph_source);
    ir_module_destroy(graph_ir);
    BCCallParameterConstraint parameter{0, VJ_TYPE_STRING};
    BCFuncDef function{};
    function.param_count = 1;
    function.has_call_contract = true;
    function.constraint_count = 1;
    function.constraint_owner_identity = owner;
    function.parameter_constraints = &parameter;
    REQUIRE((bc_func_add(module, &function)) == (0));
    size_t size = 0;
    uint8_t* original = bc_serialize(module, &size);
    REQUIRE((original) != nullptr);
    // No constants or strings: function record begins at 28, with the
    // contract presence/count/owner at 49/50/52 and first kind at 64.
    REQUIRE(static_cast<bool>(size > 66));
    REQUIRE((original[49]) == (1));
    REQUIRE((original[50]) == (1));
    REQUIRE((original[64]) == (VJ_TYPE_STRING));
    const size_t offsets[] = {49, 50, 52, 64, 60};
    const uint8_t mutations[] = {2, 2, 0, 255, 255};
    for (size_t index = 0; index < 5; ++index) {
        uint8_t* bytes = static_cast<uint8_t*>(malloc(size));
        memcpy(bytes, original, size);
        bytes[offsets[index]] = mutations[index];
        if (index == 2) memset(bytes + 52, 0x55, 8); // Nonzero dangling owner.
        // Recompute IEEE CRC32 so rejection must come from contract
        // validation, not the outer transport checksum.
        uint32_t crc = 0xffffffffU;
        for (size_t byte = 12; byte < size; ++byte) {
            crc ^= bytes[byte];
            for (int bit = 0; bit < 8; ++bit) {
                crc = (crc & 1U) ? (crc >> 1U) ^ 0xedb88320U : crc >> 1U;
            }
        }
        crc = ~crc;
        for (size_t byte = 0; byte < 4; ++byte) bytes[8 + byte] = crc >> (byte * 8);
        REQUIRE((bc_deserialize(bytes, size)) == nullptr);
        free(bytes);
    }
    free(original);
    bc_module_destroy(module);
}

TEST_CASE("linked_call_constraints_keep_original_owner") {
    Arena* arena = arena_create(4096);
    Linker* linker = linker_create(arena);
    BCModule* inputs[2] = {};
    const char* names[] = {"main", "acceptText"};
    uint64_t owners[2] = {};
    for (size_t index = 0; index < 2; ++index) {
        IRModule* ir = ir_module_create(index == 0 ? "first" : "second");
        IRType* element = ir_type_create_primitive(index == 0 ? IR_TYPE_STRING : IR_TYPE_I64);
        IRType* array = ir_type_create_array(element, 0);
        ir->types = static_cast<IRType**>(calloc(2, sizeof(IRType*)));
        ir->types[0] = element;
        ir->types[1] = array;
        ir->type_count = 2;
        IRType* parameters[] = {array};
        IRFunction* function = ir_function_create(ir, names[index],
            ir_type_create_function(ir_type_create_primitive(IR_TYPE_VOID), parameters, 1));
        function->is_exported = true;
        ir_function_add_param(function, ir_value_create_register(array, "value"));
        ir_block_append_inst(ir_block_create(function, "entry"), ir_inst_create(IR_RET_VOID, nullptr));
        inputs[index] = bc_emit_module_with_metadata_profile(ir, BC_METADATA_PROFILE_MINIMAL);
        REQUIRE((inputs[index]) != nullptr);
        owners[index] = inputs[index]->call_type_graphs[0].identity;
        ir_module_destroy(ir);
        REQUIRE(static_cast<bool>(linker_add_module(linker, inputs[index], index == 0 ? "first" : "second") >= 0));
    }
    BCModule* linked = linker_link(linker);
    REQUIRE((linked) != nullptr);
    REQUIRE(static_cast<bool>(!linker_has_errors(linker)));
    linker_free(linker);
    arena_destroy(arena);
    bc_module_destroy(inputs[0]);
    bc_module_destroy(inputs[1]);
    const char* expected[] = {"main", "acceptText", "first::main", "second::acceptText"};
    size_t size = 0;
    uint8_t* bytes = bc_serialize(linked, &size);
    REQUIRE((bytes) != nullptr);
    BCModule* restored = bc_deserialize(bytes, size);
    REQUIRE((restored) != nullptr);
    REQUIRE((restored->call_type_graph_count) == (2));
    bc_module_destroy(linked);
    free(bytes);
    REQUIRE((owners[0]) != (owners[1]));
    for (size_t index = 0; index < restored->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = restored->call_type_graphs[index];
        REQUIRE(static_cast<bool>(vj_metadata_register_artifact(graph.data, graph.size)));
    }
    for (size_t index = 0; index < 4; ++index) {
        const uint32_t function_index = bc_func_find(restored, expected[index]);
        REQUIRE((function_index) != (UINT32_MAX));
        const BCFuncDef* function = bc_func_get(restored, function_index);
        REQUIRE(static_cast<bool>(function->has_call_contract));
        REQUIRE((function->constraint_owner_identity) == (owners[index % 2]));
        REQUIRE((function->constraint_count) == (1));
        REQUIRE((function->parameter_constraints[0].type_id) == (2));
        REQUIRE((function->parameter_constraints[0].kind) == (VJ_TYPE_ARRAY));
        const VjFunctionInfo* descriptor = vj_function_find_by_artifact(owners[index % 2], 1);
        REQUIRE((descriptor) != nullptr);
        const VjFunctionParameterInfo* parameter = vj_function_parameter(descriptor, 0);
        REQUIRE((parameter) != nullptr);
        const VjTypeInfo* type = vj_type_get(parameter->type_id);
        REQUIRE((type) != nullptr);
        REQUIRE((type->element) != nullptr);
        REQUIRE((type->element->kind) == (index % 2 == 0 ? VJ_TYPE_STRING : VJ_TYPE_INT));
    }
    bc_module_destroy(restored);
}

TEST_CASE("linked_nominal_references_use_defining_graph") {
    const char* paths[] = {"/source/owner.vj", "/source/importer.vj",
                           "/source/other.vj"};
    const char* origins[] = {paths[0], paths[0], paths[2]};
    BCModule* inputs[3] = {};
    uint64_t graphs[3] = {};
    for (size_t index = 0; index < 3; ++index) {
        IRModule* ir = ir_module_create(paths[index]);
        REQUIRE((ir) != nullptr);
        IRType* response = ir_type_create_primitive(IR_TYPE_STRUCT);
        REQUIRE((response) != nullptr);
        response->name = vj_heap_strdup("Response");
        response->name_length = 8;
        response->defining_module_path = vj_heap_strdup(origins[index]);
        response->declaration_offset = 7;
        response->has_declaration_offset = true;
        ir->types = static_cast<IRType**>(vj_heap_calloc(1, sizeof(IRType*)));
        REQUIRE((ir->types) != nullptr);
        ir->types[0] = response;
        ir->type_count = 1;
        inputs[index] = bc_emit_module_with_metadata_profile(ir, BC_METADATA_PROFILE_MINIMAL);
        REQUIRE((inputs[index]) != nullptr);
        graphs[index] = inputs[index]->call_type_graphs[0].identity;
        const uint32_t schema = bc_const_add_string(inputs[index], "struct_0", 8);
        REQUIRE((schema) != (UINT32_MAX));
        REQUIRE((vj::codegen::bc_const_add_nominal_object_impl(
                      inputs[index], graphs[index], 1, schema)) != (UINT32_MAX));
        ir_module_destroy(ir);
    }
    REQUIRE((graphs[0]) != (graphs[1]));
    REQUIRE((graphs[0]) != (graphs[2]));

    Arena* arena = arena_create(4096);
    Linker* linker = linker_create(arena);
    LinkerOptions options = linker_options_default();
    options.require_entry_point = false;
    linker_set_options(linker, options);
    for (size_t index = 0; index < 3; ++index) {
        REQUIRE(static_cast<bool>(linker_add_module(linker, inputs[index], paths[index]) >= 0));
    }
    BCModule* linked = linker_link(linker);
    REQUIRE((linked) != nullptr);
    size_t owner_refs = 0;
    size_t other_refs = 0;
    for (size_t index = 0; index < linked->const_pool.count; ++index) {
        const BCConstant& constant = linked->const_pool.entries[index];
        if (constant.type != BC_TYPE_NOMINAL_OBJECT) continue;
        const auto& reference = constant.value.nominal_object;
        REQUIRE((reference.local_type_id) == (1));
        if (reference.graph_identity == graphs[0]) ++owner_refs;
        else if (reference.graph_identity == graphs[2]) ++other_refs;
        else REQUIRE(static_cast<bool>(false));
    }
    REQUIRE((owner_refs) == (2));
    REQUIRE((other_refs) == (1));
    size_t serialized_size = 0;
    uint8_t* serialized = bc_serialize(linked, &serialized_size);
    REQUIRE((serialized) != nullptr);
    BCModule* restored = bc_deserialize(serialized, serialized_size);
    REQUIRE((restored) != nullptr);
    bc_module_destroy(restored);
    vj_heap_free(serialized);
    bc_module_destroy(linked);
    linker_free(linker);
    arena_destroy(arena);

    arena = arena_create(4096);
    linker = linker_create(arena);
    linker_set_options(linker, options);
    REQUIRE(static_cast<bool>(linker_add_module(linker, inputs[1], paths[1]) >= 0));
    REQUIRE((linker_link(linker)) == nullptr);
    linker_free(linker);
    arena_destroy(arena);
    for (BCModule* input : inputs) bc_module_destroy(input);
}

TEST_CASE("metadata_aliases_share_nominal_identity_in_either_registration_order") {
    for (int owner_first = 0; owner_first < 2; ++owner_first) {
        const std::string root = owner_first
            ? "/test/nominal-owner-first/" : "/test/nominal-import-first/";
        const std::string owner_path = root + "owner.vj";
        const std::string importer_path = root + "importer.vj";
        const std::string other_path = root + "other.vj";
        const std::string paths[] = {owner_path, importer_path, other_path};
        BCModule* modules[3] = {};
        for (size_t index = 0; index < 3; ++index) {
            IRModule* ir = ir_module_create(paths[index].c_str());
            REQUIRE((ir) != nullptr);
            IRType* response = ir_type_create_primitive(IR_TYPE_STRUCT);
            REQUIRE((response) != nullptr);
            response->name = vj_heap_strdup("Response");
            response->name_length = 8;
            response->defining_module_path = vj_heap_strdup(
                index == 2 ? other_path.c_str() : owner_path.c_str());
            response->declaration_offset = 7;
            response->has_declaration_offset = true;
            ir->types = static_cast<IRType**>(vj_heap_calloc(1, sizeof(IRType*)));
            REQUIRE((ir->types) != nullptr);
            ir->types[0] = response;
            ir->type_count = 1;
            modules[index] = bc_emit_module_with_metadata_profile(
                ir, BC_METADATA_PROFILE_STANDARD);
            REQUIRE((modules[index]) != nullptr);
            ir_module_destroy(ir);
        }
        const size_t first = owner_first ? 0 : 1;
        const size_t second = owner_first ? 1 : 0;
        REQUIRE(static_cast<bool>(vj_metadata_register_artifact(
            modules[first]->metadata, modules[first]->metadata_size)));
        REQUIRE(static_cast<bool>(vj_metadata_register_artifact(
            modules[second]->metadata, modules[second]->metadata_size)));
        REQUIRE(static_cast<bool>(vj_metadata_register_artifact(
            modules[2]->metadata, modules[2]->metadata_size)));
        const VjTypeInfo* owner = vj_type_find_by_artifact_identity(
            modules[0]->metadata_identity, 1);
        const VjTypeInfo* importer = vj_type_find_by_artifact_identity(
            modules[1]->metadata_identity, 1);
        const VjTypeInfo* other = vj_type_find_by_artifact_identity(
            modules[2]->metadata_identity, 1);
        REQUIRE((owner) != nullptr);
        REQUIRE((importer) != nullptr);
        REQUIRE((other) != nullptr);
        REQUIRE((owner->id) == (importer->id));
        REQUIRE((owner->id) != (other->id));
        const std::string incompatible_path = root + "incompatible.vj";
        IRModule* incompatible_ir = ir_module_create(incompatible_path.c_str());
        REQUIRE((incompatible_ir) != nullptr);
        IRType* incompatible_field = ir_type_create_primitive(IR_TYPE_I64);
        IRType* incompatible_response = ir_type_create_primitive(IR_TYPE_STRUCT);
        REQUIRE((incompatible_field) != nullptr);
        REQUIRE((incompatible_response) != nullptr);
        incompatible_response->name = vj_heap_strdup("Response");
        incompatible_response->name_length = 8;
        incompatible_response->defining_module_path = vj_heap_strdup(owner_path.c_str());
        incompatible_response->declaration_offset = 7;
        incompatible_response->has_declaration_offset = true;
        incompatible_response->struct_type.field_types = static_cast<IRType**>(
            vj_heap_calloc(1, sizeof(IRType*)));
        incompatible_response->struct_type.field_names = static_cast<char**>(
            vj_heap_calloc(1, sizeof(char*)));
        REQUIRE((incompatible_response->struct_type.field_types) != nullptr);
        REQUIRE((incompatible_response->struct_type.field_names) != nullptr);
        incompatible_response->struct_type.field_types[0] = incompatible_field;
        incompatible_response->struct_type.field_names[0] = vj_heap_strdup("incompatible");
        incompatible_response->struct_type.field_count = 1;
        incompatible_ir->types = static_cast<IRType**>(vj_heap_calloc(2, sizeof(IRType*)));
        REQUIRE((incompatible_ir->types) != nullptr);
        incompatible_ir->types[0] = incompatible_field;
        incompatible_ir->types[1] = incompatible_response;
        incompatible_ir->type_count = 2;
        BCModule* incompatible = bc_emit_module_with_metadata_profile(
            incompatible_ir, BC_METADATA_PROFILE_STANDARD);
        REQUIRE((incompatible) != nullptr);
        REQUIRE(static_cast<bool>(!vj_metadata_register_artifact(
            incompatible->metadata, incompatible->metadata_size)));
        REQUIRE(static_cast<bool>(vj_type_find_by_artifact_identity(
            incompatible->metadata_identity, 1) == nullptr));
        bc_module_destroy(incompatible);
        ir_module_destroy(incompatible_ir);
        for (BCModule* module : modules) bc_module_destroy(module);
    }
}

TEST_CASE("deployment_artifact_preserves_metadata_closure") {
    IRModule* ir = ir_module_create("deployment_contract");
    REQUIRE((ir) != nullptr);
    IRType* string_type = ir_type_create_primitive(IR_TYPE_STRING);
    IRType* parameters[] = {string_type};
    IRFunction* function = ir_function_create(
        ir, "acceptText", ir_type_create_function(
            ir_type_create_primitive(IR_TYPE_VOID), parameters, 1));
    REQUIRE((function) != nullptr);
    ir_function_add_param(function, ir_value_create_register(string_type, "value"));
    ir_block_append_inst(ir_block_create(function, "entry"),
                         ir_inst_create(IR_RET_VOID, nullptr));
    BCModule* module = bc_emit_module_with_metadata_profile(
        ir, BC_METADATA_PROFILE_STANDARD);
    REQUIRE((module) != nullptr);
    const uint64_t owner = module->call_type_graphs[0].identity;
    module->artifact_manifest = static_cast<uint8_t*>(vj_heap_alloc(1));
    REQUIRE((module->artifact_manifest) != nullptr);
    module->artifact_manifest[0] = 1;
    module->artifact_manifest_size = 1;

    size_t size = 0;
    uint8_t* bytes = bc_serialize(module, &size);
    REQUIRE((bytes) != nullptr);
    BCModule* restored = bc_deserialize(bytes, size);
    REQUIRE((restored) != nullptr);
    REQUIRE((restored->call_type_graph_count) == (1));
    REQUIRE(static_cast<bool>(restored->call_type_graphs[0].size > 24));
    REQUIRE((bc_metadata_profile(restored->call_type_graphs[0].data,
                                  restored->call_type_graphs[0].size)) == (BC_METADATA_PROFILE_STANDARD));
    REQUIRE(static_cast<bool>(bc_metadata_validate(restored->call_type_graphs[0].data,
                                restored->call_type_graphs[0].size)));
    REQUIRE((restored->call_type_graphs[0].identity) == (owner));
    const BCFuncDef* restored_function = bc_func_get(restored, 0);
    REQUIRE((restored_function) != nullptr);
    REQUIRE((restored_function->constraint_owner_identity) == (owner));

    size_t compact_roundtrip_size = 0;
    uint8_t* compact_roundtrip = bc_serialize(restored, &compact_roundtrip_size);
    REQUIRE((compact_roundtrip) != nullptr);
    REQUIRE((compact_roundtrip_size) == (size));
    BCModule* compact_restored = bc_deserialize(compact_roundtrip, compact_roundtrip_size);
    REQUIRE((compact_restored) != nullptr);
    REQUIRE(static_cast<bool>(compact_restored->call_type_graphs[0].size > 24));
    REQUIRE((bc_metadata_profile(compact_restored->call_type_graphs[0].data,
                                  compact_restored->call_type_graphs[0].size)) == (BC_METADATA_PROFILE_STANDARD));

    bc_module_destroy(compact_restored);
    vj_heap_free(compact_roundtrip);
    bc_module_destroy(restored);
    vj_heap_free(bytes);
    bc_module_destroy(module);
    ir_module_destroy(ir);
}

TEST_CASE("deployment_serializer_preserves_metadata_closure_without_manifest") {
    IRModule* ir = ir_module_create("deployment_serializer");
    REQUIRE((ir) != nullptr);
    IRType* string_type = ir_type_create_primitive(IR_TYPE_STRING);
    IRType* parameters[] = {string_type};
    IRFunction* function = ir_function_create(
        ir, "acceptText", ir_type_create_function(
            ir_type_create_primitive(IR_TYPE_VOID), parameters, 1));
    REQUIRE((function) != nullptr);
    ir_function_add_param(function, ir_value_create_register(string_type, "value"));
    ir_block_append_inst(ir_block_create(function, "entry"),
                         ir_inst_create(IR_RET_VOID, nullptr));
    BCModule* module = bc_emit_module_with_metadata_profile(
        ir, BC_METADATA_PROFILE_STANDARD);
    REQUIRE((module) != nullptr);

    size_t size = 0;
    uint8_t* bytes = bc_serialize_deployment(module, &size);
    REQUIRE((bytes) != nullptr);
    BCModule* restored = bc_deserialize(bytes, size);
    REQUIRE((restored) != nullptr);
    REQUIRE((restored->debug_count) == (0));
    REQUIRE((restored->debug_info) == (nullptr));
    REQUIRE((restored->call_type_graph_count) == (1));
    REQUIRE(static_cast<bool>(restored->call_type_graphs[0].size > 24));
    REQUIRE((bc_metadata_profile(restored->call_type_graphs[0].data,
                                  restored->call_type_graphs[0].size)) == (BC_METADATA_PROFILE_STANDARD));
    REQUIRE(static_cast<bool>(bc_metadata_validate(restored->call_type_graphs[0].data,
                                restored->call_type_graphs[0].size)));

    bc_module_destroy(restored);
    vj_heap_free(bytes);
    bc_module_destroy(module);
    ir_module_destroy(ir);
}

TEST_CASE("startup_image_serializer_retains_runtime_type_graphs") {
    IRModule* ir = ir_module_create("startup_image_contract");
    REQUIRE((ir) != nullptr);
    IRType* string_type = ir_type_create_primitive(IR_TYPE_STRING);
    IRType* parameters[] = {string_type};
    IRFunction* function = ir_function_create(
        ir, "acceptText", ir_type_create_function(
            ir_type_create_primitive(IR_TYPE_VOID), parameters, 1));
    REQUIRE((function) != nullptr);
    ir_function_add_param(function, ir_value_create_register(string_type, "value"));
    ir_block_append_inst(ir_block_create(function, "entry"),
                         ir_inst_create(IR_RET_VOID, nullptr));
    BCModule* module = bc_emit_module_with_metadata_profile(
        ir, BC_METADATA_PROFILE_STANDARD);
    REQUIRE((module) != nullptr);
    static constexpr uint8_t native_tier_input[] = {0x56, 0x4a, 0x4e, 0x54, 0x01};
    REQUIRE(static_cast<bool>(bc_module_set_native_tier_input(module, native_tier_input,
                                            sizeof(native_tier_input))));

    size_t deployment_size = 0;
    uint8_t* deployment = bc_serialize_deployment(module, &deployment_size);
    REQUIRE((deployment) != nullptr);
    BCModule* deployment_restored = bc_deserialize(deployment, deployment_size);
    REQUIRE((deployment_restored) != nullptr);
    REQUIRE((deployment_restored->call_type_graph_count) == (1));
    REQUIRE((bc_metadata_profile(deployment_restored->call_type_graphs[0].data,
                                  deployment_restored->call_type_graphs[0].size)) == (BC_METADATA_PROFILE_STANDARD));

    size_t image_size = 0;
    uint8_t* image = bc_serialize_startup_image(module, &image_size);
    REQUIRE((image) != nullptr);
    BCModule* image_restored = bc_deserialize(image, image_size);
    REQUIRE((image_restored) != nullptr);
    REQUIRE((image_restored->native_tier_input_size) == (sizeof(native_tier_input)));
    REQUIRE((image_restored->native_tier_input) != nullptr);
    REQUIRE((std::memcmp(image_restored->native_tier_input, native_tier_input,
                          sizeof(native_tier_input))) == (0));
    REQUIRE((image_restored->call_type_graph_count) == (1));
    // Startup images retain the authenticated graph, because prepared state
    // may contain typed handler objects that require the full descriptor.
    REQUIRE(static_cast<bool>(image_restored->call_type_graphs[0].size >= 24));
    REQUIRE((bc_metadata_profile(image_restored->call_type_graphs[0].data,
                                  image_restored->call_type_graphs[0].size)) == (BC_METADATA_PROFILE_STANDARD));
    REQUIRE(static_cast<bool>(bc_metadata_validate(image_restored->call_type_graphs[0].data,
                                image_restored->call_type_graphs[0].size)));

    bc_module_destroy(image_restored);
    vj_heap_free(image);
    bc_module_destroy(deployment_restored);
    vj_heap_free(deployment);
    bc_module_destroy(module);
    ir_module_destroy(ir);
}

TEST_CASE("startup_image_publishes_mapped_bodies_on_first_call") {
#if defined(__unix__) || defined(__APPLE__)
    IRModule* ir = ir_module_create("startup_mapped_bodies");
    REQUIRE((ir) != nullptr);
    IRType* void_type = ir_type_create_primitive(IR_TYPE_VOID);
    IRType* function_type = ir_type_create_function(void_type, nullptr, 0);
    IRFunction* main_function = ir_function_create(ir, "main", function_type);
    IRFunction* cold_function = ir_function_create(ir, "coldPath", function_type);
    REQUIRE((main_function) != nullptr);
    REQUIRE((cold_function) != nullptr);
    ir_block_append_inst(ir_block_create(main_function, "entry"),
                         ir_inst_create(IR_RET_VOID, nullptr));
    ir_block_append_inst(ir_block_create(cold_function, "entry"),
                         ir_inst_create(IR_RET_VOID, nullptr));

    BCModule* module = bc_emit_module_with_metadata_profile(
        ir, BC_METADATA_PROFILE_STANDARD);
    REQUIRE((module) != nullptr);
    size_t image_size = 0;
    uint8_t* image = bc_serialize_startup_image(module, &image_size);
    REQUIRE((image) != nullptr);
    void* mapping = mmap(nullptr, image_size, PROT_READ | PROT_WRITE,
                         MAP_PRIVATE | MAP_ANON, -1, 0);
    REQUIRE(static_cast<bool>(mapping != MAP_FAILED));
    memcpy(mapping, image, image_size);
    REQUIRE((mprotect(mapping, image_size, PROT_READ)) == (0));
    BCModule* restored = bc_deserialize_with_backing(
        static_cast<const uint8_t*>(mapping), image_size, mapping, image_size);
    REQUIRE((restored) != nullptr);
    REQUIRE(static_cast<bool>(bc_enable_mapped_lazy_bodies(restored)));
    const uint32_t main_index = bc_func_find(restored, "main");
    const uint32_t cold_index = bc_func_find(restored, "coldPath");
    REQUIRE((main_index) != (UINT32_MAX));
    REQUIRE((cold_index) != (UINT32_MAX));
    REQUIRE((bc_func_get(restored, main_index)->reserved) == (BC_FUNC_BODY_READY));
    REQUIRE((bc_func_get(restored, cold_index)->reserved) == (BC_FUNC_BODY_LAZY));
    REQUIRE(static_cast<bool>(bc_materialize_mapped_function_body(restored, cold_index)));
    REQUIRE((bc_func_get(restored, cold_index)->reserved) == (BC_FUNC_BODY_READY));

    bc_module_destroy(restored);
    vj_heap_free(image);
    bc_module_destroy(module);
    ir_module_destroy(ir);
#else
    printf(" skipped (mapped backing is platform-specific)");
#endif
}

TEST_CASE("async_resume_points_survive_artifact_roundtrip") {
    BCModule* module = bc_module_create("async_resume_points");
    REQUIRE((module) != nullptr);
    const uint32_t name_idx = bc_const_add_string(module, "asyncEntry", 10);
    BCFuncDef definition{};
    definition.name_idx = name_idx;
    definition.flags = static_cast<uint8_t>(BC_FUNC_FLAG_ASYNC |
                                            BC_FUNC_FLAG_ASYNC_WRAPPER);
    definition.reserved = BC_FUNC_BODY_READY;
    REQUIRE((bc_func_add(module, &definition)) != (UINT32_MAX));
    bc_emit_op(module, BC_NOP);
    bc_emit_op(module, BC_RETURN_VOID);
    module->func_table.functions[0].code_offset = 0;
    module->func_table.functions[0].code_size = 2;
    const BCAsyncResumePoint point{0, 0, 1, 0, 0, 0, 0};
    REQUIRE(static_cast<bool>(bc_module_add_async_resume_point(module, &point)));

    size_t size = 0;
    uint8_t* bytes = bc_serialize_startup_image(module, &size);
    REQUIRE((bytes) != nullptr);
    BCModule* restored = bc_deserialize(bytes, size);
    REQUIRE((restored) != nullptr);
    REQUIRE(static_cast<bool>((bc_func_get(restored, 0)->flags & BC_FUNC_FLAG_ASYNC_WRAPPER) != 0));
    REQUIRE((restored->async_resume_point_count) == (1));
    const BCAsyncResumePoint* restored_point = bc_module_find_async_resume_point(
        restored, 0, 1);
    REQUIRE((restored_point) != nullptr);
    REQUIRE((restored_point->suspend_offset) == (0));

    bc_module_destroy(restored);
    vj_heap_free(bytes);
    bc_module_destroy(module);
}

TEST_CASE("serialize_with_constants") {
    BCModule* mod = bc_module_create("test");
    bc_const_add_int(mod, 42);
    bc_const_add_float(mod, 3.14);
    bc_const_add_string(mod, "hello", 5);

    size_t size;
    uint8_t* data = bc_serialize(mod, &size);
    REQUIRE((data) != nullptr);

    // Deserialize and verify
    BCModule* mod2 = bc_deserialize(data, size);
    REQUIRE((mod2) != nullptr);
    REQUIRE((mod2->const_pool.count) == (3));

    const BCConstant* c0 = bc_const_get(mod2, 0);
    REQUIRE((c0->value.i64) == (42));

    free(data);
    bc_module_destroy(mod);
    bc_module_destroy(mod2);
}

TEST_CASE("serialize_with_functions") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "main", 4);
    BCFuncDef const func = {.name_idx = name,
                            .code_offset = 0,
                            .code_size = 4,
                            .max_stack = 8,
                            .max_locals = 4,
                            .param_count = 2,
                            .return_type = BC_TYPE_I64,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    // Add some code
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);

    size_t size;
    uint8_t* data = bc_serialize(mod, &size);
    REQUIRE((data) != nullptr);

    BCModule* mod2 = bc_deserialize(data, size);
    REQUIRE((mod2) != nullptr);
    REQUIRE((mod2->func_table.count) == (1));
    REQUIRE((mod2->code_size) == (4));

    const BCFuncDef* f = bc_func_get(mod2, 0);
    REQUIRE((f->max_stack) == (8));
    REQUIRE((f->param_count) == (2));
    REQUIRE((f->return_type) == (BC_TYPE_I64));

    free(data);
    bc_module_destroy(mod);
    bc_module_destroy(mod2);
}

TEST_CASE("serialize_linked_module_larger_than_legacy_limits") {
    BCModule* mod = bc_module_create("linked_application");
    REQUIRE((mod) != nullptr);

    uint32_t const name = bc_const_add_string(mod, "linked", 6);
    BCFuncDef const func = {
        .name_idx = name,
        .code_offset = 0,
        .code_size = 0,
        .max_stack = 1,
        .max_locals = 0,
        .param_count = 0,
        .return_type = BC_TYPE_NULL,
        .flags = 0,
        .reserved = 0,
    };
    for (uint32_t i = 0; i < 5000; i++) {
        REQUIRE((bc_func_add(mod, &func)) == (i));
    }
    for (size_t i = 0; i <= static_cast<size_t>(1024) * 1024; i++) {
        bc_emit_op(mod, BC_NOP);
    }
    REQUIRE((mod->func_table.count) == (5000));
    REQUIRE((mod->code_size) == ((static_cast<size_t>(1024) * 1024) + 1));

    size_t size = 0;
    uint8_t* data = bc_serialize(mod, &size);
    REQUIRE((data) != nullptr);
    BCModule* restored = bc_deserialize(data, size);
    REQUIRE((restored) != nullptr);
    REQUIRE((restored->func_table.count) == (5000));
    REQUIRE((restored->code_size) == ((static_cast<size_t>(1024) * 1024) + 1));

    free(data);
    bc_module_destroy(restored);
    bc_module_destroy(mod);
}

TEST_CASE("deserialize_invalid_magic") {
    uint8_t data[] = { 0x00, 0x00, 0x00, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16 };
    BCModule const* mod = bc_deserialize(data, 16);
    REQUIRE((mod) == nullptr);
}

TEST_CASE("deserialize_invalid_size") {
    uint8_t data[] = { 0x43, 0x4A, 0x42, 0x56, 1, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, 0, 0 };
    BCModule const* mod = bc_deserialize(data, 16);
    REQUIRE((mod) == nullptr);  // Size mismatch
}

// ============================================================================
// File I/O Tests
// ============================================================================

TEST_CASE("write_read_file") {
    BCModule* mod = bc_module_create("file_test");
    bc_const_add_int(mod, 123);
    bc_const_add_string(mod, "test", 4);
    bc_emit_op(mod, BC_CONST_I8);
    bc_emit_op(mod, BC_RETURN);

    const char* filename = "/tmp/test_bytecode.vjbc";
    bool const written = bc_write_file(mod, filename);
    REQUIRE(static_cast<bool>(written));

    BCModule* mod2 = bc_read_file(filename);
    REQUIRE((mod2) != nullptr);
    REQUIRE((mod2->const_pool.count) == (2));
    REQUIRE((mod2->code_size) == (2));

    bc_module_destroy(mod);
    bc_module_destroy(mod2);

    // Clean up
    remove(filename); // NOLINT(misc-include-cleaner): remove is the C runtime filesystem operation used by this fixture.
}

TEST_CASE("read_nonexistent_file") {
    BCModule const* mod = bc_read_file("/tmp/nonexistent_file.vjbc");
    REQUIRE((mod) == nullptr);
}

// ============================================================================
// Verification Tests
// ============================================================================

TEST_CASE("verify_empty_module") {
    BCModule* mod = bc_module_create("test");
    bool const valid = bc_verify(mod);
    REQUIRE(static_cast<bool>(valid));
    bc_module_destroy(mod);
}

TEST_CASE("verify_managed_sequence_operand_underflow") {
    // Net stack delta alone cannot prove that consumed operands exist.
    for (auto op : {BC_A_PUSH, BC_S_CONCAT_PARTS}) {
        auto* mod = bc_module_create("missing-sequence-operand");
        const auto name = bc_const_add_string(mod, "main", 4);
        if (op == BC_A_PUSH) bc_emit_op(mod, BC_CONST_NULL);
        bc_emit_op(mod, op);
        bc_emit_op(mod, BC_RETURN_VOID);
        BCFuncDef function{};
        function.name_idx = name;
        function.code_size = mod->code_size;
        function.max_stack = 2;
        bc_func_add(mod, &function);
        REQUIRE(static_cast<bool>(!bc_verify(mod)));
        bc_module_destroy(mod);
    }
}

TEST_CASE("verify_simple_function") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "main", 4);

    // Start emitting code
    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op(mod, BC_CONST_I8);
    mod->code[mod->code_size++] = 42;
    bc_emit_op(mod, BC_RETURN);
    uint32_t const code_end = bc_get_code_pos(mod);

    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = code_end - code_start,
                            .max_stack = 1,
                            .max_locals = 0,
                            .param_count = 0,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    bool const valid = bc_verify(mod);
    REQUIRE(static_cast<bool>(valid));

    bc_module_destroy(mod);
}

TEST_CASE("verify_invalid_constant_index") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "main", 4);

    // Emit code with invalid constant index
    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op_u16(mod, BC_CONST, 9999);  // Invalid index
    bc_emit_op(mod, BC_RETURN);
    uint32_t const code_end = bc_get_code_pos(mod);

    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = code_end - code_start,
                            .max_stack = 1,
                            .max_locals = 0,
                            .param_count = 0,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    bool const valid = bc_verify(mod);
    REQUIRE(static_cast<bool>(!valid));  // Should fail verification

    bc_module_destroy(mod);
}

TEST_CASE("dynamic_and_nominal_object_opcodes_are_distinct") {
    for (bool nominal : {false, true}) {
        BCModule* mod = bc_module_create("object-opcode-contract");
        REQUIRE((mod) != nullptr);
        const uint32_t name = bc_const_add_string(mod, "main", 4);
        const uint32_t invalid_type = bc_const_add_string(mod, "not-a-type", 10);
        REQUIRE((name) != (UINT32_MAX));
        REQUIRE((invalid_type) != (UINT32_MAX));
        const uint32_t code_start = bc_get_code_pos(mod);
        if (nominal) {
            bc_emit_op_u16(mod, BC_O_NEW, static_cast<uint16_t>(invalid_type));
        } else {
            bc_emit_op(mod, BC_O_NEW_DYNAMIC);
        }
        bc_emit_op(mod, BC_RETURN);
        const uint32_t code_end = bc_get_code_pos(mod);
        const BCFuncDef function = {
            .name_idx = name,
            .code_offset = code_start,
            .code_size = code_end - code_start,
            .max_stack = 1,
            .max_locals = 0,
            .param_count = 0,
            .return_type = BC_TYPE_OBJECT,
            .flags = 0,
            .reserved = 0,
        };
        REQUIRE((bc_func_add(mod, &function)) != (UINT32_MAX));
        REQUIRE((bc_verify(mod)) == (!nominal));
        bc_module_destroy(mod);
    }
}

TEST_CASE("nominal_object_reference_cannot_be_loaded_as_value") {
    BCModule* mod = bc_module_create("nominal-reference-value");
    REQUIRE((mod) != nullptr);
    const uint32_t name = bc_const_add_string(mod, "main", 4);
    const uint32_t reference = bc_const_add_int(mod, 0);
    REQUIRE((name) != (UINT32_MAX));
    REQUIRE((reference) != (UINT32_MAX));
    mod->const_pool.entries[reference].type = BC_TYPE_NOMINAL_OBJECT;
    mod->const_pool.entries[reference].value.nominal_object = {1, 1, name};
    bc_emit_op_u16(mod, BC_CONST, static_cast<uint16_t>(reference));
    bc_emit_op(mod, BC_RETURN);
    BCFuncDef function{};
    function.name_idx = name;
    function.code_size = static_cast<uint32_t>(mod->code_size);
    function.max_stack = 1;
    REQUIRE((bc_func_add(mod, &function)) != (UINT32_MAX));
    REQUIRE(static_cast<bool>(!bc_verify(mod)));
    bc_module_destroy(mod);
}

TEST_CASE("verify_variant_new_operand_contract") {
    BCModule* mod = bc_module_create("variant_positive");
    uint32_t const name = bc_const_add_string(mod, "main", 4);
    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op_u8(mod, BC_VARIANT_NEW, 0);
    bc_emit_u16_raw(mod, 0x5678);
    bc_emit_u16_raw(mod, 0x1234);
    bc_emit_op(mod, BC_RETURN);
    uint32_t const code_end = bc_get_code_pos(mod);
    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = code_end - code_start,
                            .max_stack = 1,
                            .max_locals = 0,
                            .param_count = 0,
                            .return_type = BC_TYPE_OBJECT,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);
    REQUIRE(static_cast<bool>(bc_verify(mod)));
    bc_module_destroy(mod);
}

TEST_CASE("verify_truncated_variant_new_rejected") {
    BCModule* mod = bc_module_create("variant_negative");
    uint32_t const name = bc_const_add_string(mod, "main", 4);
    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op_u8(mod, BC_VARIANT_NEW, 1);
    bc_emit_op(mod, BC_RETURN);
    uint32_t const code_end = bc_get_code_pos(mod);
    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = code_end - code_start,
                            .max_stack = 1,
                            .max_locals = 0,
                            .param_count = 0,
                            .return_type = BC_TYPE_OBJECT,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);
    REQUIRE(static_cast<bool>(!bc_verify(mod)));
    bc_module_destroy(mod);
}

TEST_CASE("verify_db_row_opcode_contract") {
    IRModule* ir = ir_module_create("/source/db-row-positive.vj");
    REQUIRE((ir) != nullptr);
    IRType* row = ir_type_create_primitive(IR_TYPE_STRUCT);
    REQUIRE((row) != nullptr);
    row->name = vj_heap_strdup("Row");
    row->name_length = 3;
    row->defining_module_path = vj_heap_strdup("/source/db-row-positive.vj");
    row->declaration_offset = 1;
    row->has_declaration_offset = true;
    ir->types = static_cast<IRType**>(vj_heap_calloc(1, sizeof(IRType*)));
    REQUIRE((ir->types) != nullptr);
    ir->types[0] = row;
    ir->type_count = 1;
    BCModule* mod = bc_emit_module_with_metadata_profile(ir, BC_METADATA_PROFILE_MINIMAL);
    REQUIRE((mod) != nullptr);
    ir_module_destroy(ir);
    uint32_t const name = bc_const_add_string(mod, "main", 4);
    uint32_t const schema_index =
        bc_const_add_type(mod, BC_TYPE_OBJECT, "struct_2_id_1:id,title");
    uint32_t const type_index = vj::codegen::bc_const_add_nominal_object_impl(
        mod, mod->call_type_graphs[0].identity, 1, schema_index);
    REQUIRE((type_index) != (UINT32_MAX));
    uint32_t const spec_index = bc_const_add_string(mod, "4294967296,1", 12);
    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op(mod, BC_CONST_NULL);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_A_PUSH_DB_ROW);
    bc_emit_u16_raw(mod, static_cast<uint16_t>(type_index));
    bc_emit_u16_raw(mod, static_cast<uint16_t>(spec_index));
    bc_emit_op(mod, BC_RETURN);
    uint32_t const code_end = bc_get_code_pos(mod);
    BCFuncDef const function = {.name_idx = name,
                                .code_offset = code_start,
                                .code_size = code_end - code_start,
                                .max_stack = 2,
                                .max_locals = 0,
                                .param_count = 0,
                                .return_type = BC_TYPE_ARRAY,
                                .flags = 0,
                                .reserved = 0};
    bc_func_add(mod, &function);
    REQUIRE(static_cast<bool>(bc_verify(mod)));
    bc_module_destroy(mod);
}

TEST_CASE("verify_db_row_opcode_rejects_invalid_metadata") {
    BCModule* mod = bc_module_create("db-row-negative");
    uint32_t const name = bc_const_add_string(mod, "main", 4);
    uint32_t const type_index =
        bc_const_add_type(mod, BC_TYPE_OBJECT, "struct_1_id_1:id");
    uint32_t const invalid_spec_index = bc_const_add_int(mod, 7);
    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op(mod, BC_CONST_NULL);
    bc_emit_op_u8(mod, BC_CONST_I8, 0);
    bc_emit_op(mod, BC_A_PUSH_DB_ROW);
    bc_emit_u16_raw(mod, static_cast<uint16_t>(type_index));
    bc_emit_u16_raw(mod, static_cast<uint16_t>(invalid_spec_index));
    bc_emit_op(mod, BC_RETURN);
    uint32_t const code_end = bc_get_code_pos(mod);
    BCFuncDef const function = {.name_idx = name,
                                .code_offset = code_start,
                                .code_size = code_end - code_start,
                                .max_stack = 2,
                                .max_locals = 0,
                                .param_count = 0,
                                .return_type = BC_TYPE_ARRAY,
                                .flags = 0,
                                .reserved = 0};
    bc_func_add(mod, &function);
    REQUIRE(static_cast<bool>(!bc_verify(mod)));
    bc_module_destroy(mod);
}

TEST_CASE("verify_detailed") {
    BCModule* mod = bc_module_create("test");

    // Create valid module
    uint32_t const name = bc_const_add_string(mod, "main", 4);
    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op(mod, BC_RETURN_VOID);

    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = 1,
                            .max_stack = 0,
                            .max_locals = 0,
                            .param_count = 0,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    BCVerifyResult result = bc_verify_detailed(mod);
    REQUIRE(static_cast<bool>(result.is_valid));
    REQUIRE((result.error_count) == (0));

    bc_verify_result_free(&result);
    bc_module_destroy(mod);
}

// ============================================================================
// Disassembly Tests
// ============================================================================

static char disasm_output[4096];
static size_t disasm_len;

static void capture_disasm(const char* line, void* ctx) {
    (void)ctx;
    size_t const len = strlen(line);
    if (disasm_len + len + 1 < sizeof(disasm_output)) {
        memcpy(disasm_output + disasm_len, line, len);
        disasm_len += len;
        disasm_output[disasm_len++] = '\n';
        disasm_output[disasm_len] = '\0';
    }
}

TEST_CASE("disassemble_instruction") {
    uint8_t code[] = { BC_NOP, BC_POP, BC_I_ADD };
    char buffer[64];

    int size = bc_disassemble_instruction(code, 0, buffer, sizeof(buffer));
    REQUIRE((size) == (1));
    REQUIRE(static_cast<bool>(strstr(buffer, "nop") != nullptr));

    size = bc_disassemble_instruction(code, 1, buffer, sizeof(buffer));
    REQUIRE((size) == (1));
    REQUIRE(static_cast<bool>(strstr(buffer, "pop") != nullptr));
}

TEST_CASE("disassemble_with_operand") {
    uint8_t code[] = { BC_CONST_I8, 42, BC_LOAD_LOCAL, 5 };
    char buffer[64];

    int const size = bc_disassemble_instruction(code, 0, buffer, sizeof(buffer));
    REQUIRE((size) == (2));
    REQUIRE(static_cast<bool>(strstr(buffer, "const_i8") != nullptr));
    REQUIRE(static_cast<bool>(strstr(buffer, "42") != nullptr));
}

TEST_CASE("disassemble_function") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "add", 3);

    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);

    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = 4,
                            .max_stack = 2,
                            .max_locals = 2,
                            .param_count = 2,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    disasm_len = 0;
    bc_disassemble_function(mod, 0, capture_disasm, nullptr);

    REQUIRE(static_cast<bool>(strstr(disasm_output, "add") != nullptr));
    REQUIRE(static_cast<bool>(strstr(disasm_output, "load_local_0") != nullptr));
    REQUIRE(static_cast<bool>(strstr(disasm_output, "i_add") != nullptr));
    REQUIRE(static_cast<bool>(strstr(disasm_output, "return") != nullptr));

    bc_module_destroy(mod);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("collect_stats") {
    BCModule* mod = bc_module_create("test");

    bc_const_add_int(mod, 42);
    bc_const_add_string(mod, "hello", 5);

    uint32_t const name = bc_const_add_string(mod, "main", 4);

    uint32_t const code_start = bc_get_code_pos(mod);
    bc_emit_op(mod, BC_NOP);
    bc_emit_op(mod, BC_NOP);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);

    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = 4,
                            .max_stack = 2,
                            .max_locals = 0,
                            .param_count = 0,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    BCStats const stats = bc_collect_stats(mod);

    REQUIRE((stats.function_count) == (1));
    REQUIRE((stats.constant_count) == (3));
    REQUIRE((stats.total_code_size) == (4));
    REQUIRE((stats.instruction_count) == (4));
    REQUIRE((stats.opcode_counts[BC_NOP]) == (2));
    REQUIRE((stats.opcode_counts[BC_I_ADD]) == (1));
    REQUIRE((stats.opcode_counts[BC_RETURN]) == (1));

    bc_module_destroy(mod);
}

// ============================================================================
// Debug Info Tests
// ============================================================================

TEST_CASE("debug_add_line") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "main", 4);
    BCFuncDef const func = {.name_idx = name, .code_offset = 0, .code_size = 0,
                            .max_stack = 0, .max_locals = 0, .param_count = 0,
                            .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    uint32_t const func_idx = bc_func_add(mod, &func);

    bc_debug_add_line(mod, func_idx, 0, 10);
    bc_debug_add_line(mod, func_idx, 5, 11);
    bc_debug_add_line(mod, func_idx, 10, 12);

    REQUIRE((mod->debug_count) == (1));
    REQUIRE((mod->debug_info[0].line_count) == (3));
    REQUIRE((mod->debug_info[0].lines[0].line) == (10));
    REQUIRE((mod->debug_info[0].lines[1].line) == (11));

    bc_module_destroy(mod);
}

TEST_CASE("debug_add_local") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "main", 4);
    BCFuncDef const func = {.name_idx = name, .code_offset = 0, .code_size = 0,
                            .max_stack = 0, .max_locals = 0, .param_count = 0,
                            .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    uint32_t const func_idx = bc_func_add(mod, &func);

    bc_debug_add_local(mod, func_idx, "x", 0, 0, 100);
    bc_debug_add_local(mod, func_idx, "y", 1, 10, 100);

    REQUIRE((mod->debug_count) == (1));
    REQUIRE((mod->debug_info[0].local_count) == (2));
    REQUIRE((mod->debug_info[0].locals[0].slot) == (0));
    REQUIRE((mod->debug_info[0].locals[1].slot) == (1));

    bc_module_destroy(mod);
}

TEST_CASE("debug_add_local_ignores_null_name") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "main", 4);
    BCFuncDef const func = {.name_idx = name, .code_offset = 0, .code_size = 0,
                            .max_stack = 0, .max_locals = 0, .param_count = 0,
                            .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    uint32_t const func_idx = bc_func_add(mod, &func);

    bc_debug_add_local(mod, func_idx, nullptr, 0, 0, 100);

    REQUIRE((mod->debug_count) == (0));

    bc_debug_add_local(mod, func_idx, "x", 0, 0, 100);
    REQUIRE((mod->debug_count) == (1));
    REQUIRE((mod->debug_info[0].local_count) == (1));

    bc_module_destroy(mod);
}

TEST_CASE("debug_reset_function_clears_existing_entries") {
    BCModule* mod = bc_module_create("test");

    uint32_t const name = bc_const_add_string(mod, "main", 4);
    BCFuncDef const func = {.name_idx = name, .code_offset = 0, .code_size = 0,
                            .max_stack = 0, .max_locals = 0, .param_count = 0,
                            .return_type = BC_TYPE_NULL, .flags = 0, .reserved = 0};
    uint32_t const func_idx = bc_func_add(mod, &func);

    bc_debug_add_line(mod, func_idx, 12, 34);
    bc_debug_add_local(mod, func_idx, "value", 1, 0, 8);

    REQUIRE((mod->debug_count) == (1));
    REQUIRE((mod->debug_info[0].line_count) == (1));
    REQUIRE((mod->debug_info[0].local_count) == (1));

    bc_debug_reset_function(mod, func_idx);

    REQUIRE((mod->debug_count) == (1));
    REQUIRE((mod->debug_info[0].line_count) == (0));
    REQUIRE((mod->debug_info[0].local_count) == (0));
    REQUIRE((mod->debug_info[0].lines) == nullptr);
    REQUIRE((mod->debug_info[0].locals) == nullptr);

    bc_debug_add_line(mod, func_idx, 40, 50);
    bc_debug_add_local(mod, func_idx, "value2", 2, 4, 9);

    REQUIRE((mod->debug_info[0].line_count) == (1));
    REQUIRE((mod->debug_info[0].local_count) == (1));
    REQUIRE((mod->debug_info[0].lines[0].pc) == (40));
    REQUIRE((mod->debug_info[0].lines[0].line) == (50));
    REQUIRE((mod->debug_info[0].locals[0].slot) == (2));

    bc_module_destroy(mod);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE("retained_ir_survives_owner_release") {
    IRModule* ir = ir_module_create("retained");
    REQUIRE((ir) != nullptr);
    BCModule* bytecode = bc_emit_module(ir);
    REQUIRE((bytecode) != nullptr);
    REQUIRE(static_cast<bool>(bc_module_retain_ir(bytecode, ir)));

    // The compiler owner may release its reference immediately after emission.
    ir_module_destroy(ir);
    REQUIRE((bytecode->retained_ir) != nullptr);
    REQUIRE(std::strcmp((bytecode->retained_ir->name), ("retained")) == 0);

    bc_module_destroy(bytecode);
}

TEST_CASE("complete_add_function") {
    // Create a complete "add" function: add(a, b) = a + b
    BCModule* mod = bc_module_create("math");

    // Add function name
    uint32_t const name = bc_const_add_string(mod, "add", 3);

    // Record code start
    uint32_t const code_start = bc_get_code_pos(mod);

    // Function body:
    // LOAD_LOCAL_0   ; push a
    // LOAD_LOCAL_1   ; push b
    // I_ADD          ; add them
    // RETURN         ; return result
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op(mod, BC_LOAD_LOCAL_1);
    bc_emit_op(mod, BC_I_ADD);
    bc_emit_op(mod, BC_RETURN);

    uint32_t const code_size = bc_get_code_pos(mod) - code_start;

    // Add function definition
    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = code_size,
                            .max_stack = 2,
                            .max_locals = 2,
                            .param_count = 2,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    // Verify
    bool const valid = bc_verify(mod);
    REQUIRE(static_cast<bool>(valid));

    // Serialize and deserialize
    size_t size;
    uint8_t* data = bc_serialize(mod, &size);
    REQUIRE((data) != nullptr);

    BCModule* mod2 = bc_deserialize(data, size);
    REQUIRE((mod2) != nullptr);

    // Verify deserialized module
    REQUIRE((mod2->func_table.count) == (1));
    REQUIRE((mod2->code_size) == (4));

    uint32_t const found = bc_func_find(mod2, "add");
    REQUIRE((found) == (0));

    free(data);
    bc_module_destroy(mod);
    bc_module_destroy(mod2);
}

TEST_CASE("linker_rejects_duplicate_canonical_function_identity") {
    BCModule* first = bc_module_create("first");
    BCModule* second = bc_module_create("second");
    REQUIRE((first) != nullptr);
    REQUIRE((second) != nullptr);

    const auto add_function = [](BCModule* module) {
        const uint32_t name = bc_const_add_string(module, "duplicate", 9);
        const uint32_t code_start = bc_get_code_pos(module);
        bc_emit_op(module, BC_RETURN_VOID);
        const BCFuncDef function = {.name_idx = name,
                                    .code_offset = code_start,
                                    .code_size = bc_get_code_pos(module) - code_start,
                                    .max_stack = 0,
                                    .max_locals = 0,
                                    .param_count = 0,
                                    .return_type = BC_TYPE_NULL,
                                    .flags = BC_FUNC_FLAG_EXPORTED,
                                    .reserved = BC_FUNC_BODY_READY};
        return bc_func_add(module, &function) != UINT32_MAX;
    };
    REQUIRE(static_cast<bool>(add_function(first)));
    REQUIRE(static_cast<bool>(add_function(second)));

    Arena* arena = arena_create(4096);
    REQUIRE((arena) != nullptr);
    Linker* linker = linker_create(arena);
    REQUIRE((linker) != nullptr);
    LinkerOptions options = linker_options_default();
    options.require_entry_point = false;
    linker_set_options(linker, options);
    REQUIRE((linker_add_module(linker, first, "first")) == (0));
    REQUIRE((linker_add_module(linker, second, "second")) == (1));
    REQUIRE((linker_link(linker)) == nullptr);
    size_t error_count = 0;
    const char* const* errors = linker_get_errors(linker, &error_count);
    REQUIRE(static_cast<bool>(error_count > 0));
    REQUIRE((errors) != nullptr);
    REQUIRE(std::strcmp((errors[error_count - 1]), ("Duplicate canonical function identity")) == 0);

    linker_free(linker);
    arena_destroy(arena);
    bc_module_destroy(first);
    bc_module_destroy(second);
}

TEST_CASE("complete_factorial_function") {
    // Create a factorial function with a loop
    BCModule* mod = bc_module_create("math");

    uint32_t const name = bc_const_add_string(mod, "factorial", 9);

    uint32_t const code_start = bc_get_code_pos(mod);

    // result = 1
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op_u8(mod, BC_STORE_LOCAL, 1);  // result in slot 1

    // loop: if n <= 1 goto end
    uint32_t const loop_start = bc_get_code_pos(mod) - code_start;
    bc_emit_op(mod, BC_LOAD_LOCAL_0);       // n
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_CMP_LE);
    bc_emit_op(mod, BC_JUMP_IF_TRUE);
    uint32_t const patch1 = bc_get_code_pos(mod);
    mod->code[mod->code_size++] = 0;
    mod->code[mod->code_size++] = 0;

    // result = result * n
    bc_emit_op_u8(mod, BC_LOAD_LOCAL, 1);   // result
    bc_emit_op(mod, BC_LOAD_LOCAL_0);       // n
    bc_emit_op(mod, BC_I_MUL);
    bc_emit_op_u8(mod, BC_STORE_LOCAL, 1);

    // n = n - 1
    bc_emit_op(mod, BC_LOAD_LOCAL_0);
    bc_emit_op_u8(mod, BC_CONST_I8, 1);
    bc_emit_op(mod, BC_I_SUB);
    bc_emit_op_u8(mod, BC_STORE_LOCAL, 0);

    // goto loop
    bc_emit_op(mod, BC_JUMP);
    uint32_t const current = bc_get_code_pos(mod);
    int16_t const offset = (int16_t)(loop_start - (current - code_start + 2));
    mod->code[mod->code_size++] = (uint8_t)(offset & 0xFF);
    mod->code[mod->code_size++] = (uint8_t)(offset >> 8);

    // end: return result
    uint32_t const end_offset = bc_get_code_pos(mod) - code_start;
    bc_emit_op_u8(mod, BC_LOAD_LOCAL, 1);
    bc_emit_op(mod, BC_RETURN);

    // Patch the jump to end
    int16_t const patch_offset = (int16_t)(end_offset - (patch1 - code_start + 2));
    bc_patch_u16(mod, patch1, (uint16_t)patch_offset);

    uint32_t const code_size = bc_get_code_pos(mod) - code_start;

    BCFuncDef const func = {.name_idx = name,
                            .code_offset = code_start,
                            .code_size = code_size,
                            .max_stack = 2,
                            .max_locals = 2,
                            .param_count = 1,
                            .return_type = BC_TYPE_NULL,
                            .flags = 0,
                            .reserved = 0};
    bc_func_add(mod, &func);

    // This test just verifies we can create complex bytecode
    REQUIRE((mod->func_table.count) == (1));
    REQUIRE(static_cast<bool>(mod->code_size > 20));

    bc_module_destroy(mod);
}

TEST_CASE("introspection_metadata_emission_roundtrip") {
    IRModule* ir_module = ir_module_create("reflection_fixture");
    REQUIRE((ir_module) != nullptr);

    IRType* int_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* params[] = {int_type};
    IRType* function_type = ir_type_create_function(int_type, params, 1);
    IRFunction* function = ir_function_create(ir_module, "answer", function_type);
    REQUIRE((function) != nullptr);
    function->is_exported = true;
    IRValue* argument = ir_value_create_register(int_type, "input");
    REQUIRE((argument) != nullptr);
    ir_function_add_param(function, argument);
    IRBasicBlock* entry = ir_block_create(function, "entry");
    REQUIRE((entry) != nullptr);
    function->entry_block = entry;
    IRValue* result = ir_value_create_const_int(42, IR_TYPE_I64);
    IRInstruction* ret = ir_inst_create(IR_RET, int_type);
    REQUIRE((ret) != nullptr);
    ir_inst_add_operand(ret, result);
    ir_block_append_inst(entry, ret);
    // Full metadata embeds the compiler-owned source snapshot, so this
    // low-level fixture must point at an existing source file rather than a
    // synthetic path that cannot be read during emission.
    ret->debug_loc.file = __FILE__;
    ret->debug_loc.line = 7;

    BCModule* module = bc_emit_module(ir_module);
    REQUIRE((module) != nullptr);
    size_t metadata_size = 0;
    const uint8_t* metadata = bc_metadata_data(module, &metadata_size);
    REQUIRE((metadata) != nullptr);
    REQUIRE(static_cast<bool>(metadata_size > 20));
    REQUIRE(static_cast<bool>(bc_metadata_validate(metadata, metadata_size)));
    REQUIRE((metadata[0]) == ((uint8_t)(BC_METADATA_MAGIC & 0xFFU)));

    size_t serialized_size = 0;
    uint8_t* serialized = bc_serialize(module, &serialized_size);
    REQUIRE((serialized) != nullptr);
    BCModule* restored = bc_deserialize(serialized, serialized_size);
    REQUIRE((restored) != nullptr);
    size_t restored_metadata_size = 0;
    const uint8_t* restored_metadata = bc_metadata_data(restored, &restored_metadata_size);
    REQUIRE((restored_metadata_size) == (metadata_size));
    REQUIRE(static_cast<bool>(memcmp(restored_metadata, metadata, metadata_size) == 0));

    const char* const deployed_path = "/tmp/vj-introspection-deployed-fixture.vjbc";
    FILE* deployed_file = std::fopen(deployed_path, "wb");
    REQUIRE((deployed_file) != nullptr);
    REQUIRE((std::fwrite(serialized, 1, serialized_size, deployed_file)) == (serialized_size));
    std::fclose(deployed_file);
    REQUIRE(static_cast<bool>(vj_metadata_register_bytecode_file(deployed_path)));
    std::remove(deployed_path);

    IRModule* minimal_ir = ir_module_create("minimal_fixture");
    BCModule* minimal = bc_emit_module_with_metadata_profile(
        minimal_ir, BC_METADATA_PROFILE_MINIMAL);
    REQUIRE((minimal) != nullptr);
    size_t minimal_size = 0;
    const uint8_t* minimal_data = bc_metadata_data(minimal, &minimal_size);
    REQUIRE(static_cast<bool>(bc_metadata_validate(minimal_data, minimal_size)));
    REQUIRE((bc_metadata_profile(minimal_data, minimal_size)) == (BC_METADATA_PROFILE_MINIMAL));
    REQUIRE(static_cast<bool>(bc_metadata_identity(minimal_data, minimal_size) != 0));
    BCModule* full = bc_emit_module_with_metadata_profile(ir_module, BC_METADATA_PROFILE_FULL);
    REQUIRE((full) != nullptr);
    size_t full_size = 0;
    const uint8_t* full_data = bc_metadata_data(full, &full_size);
    REQUIRE(static_cast<bool>(bc_metadata_validate(full_data, full_size)));
    REQUIRE((bc_metadata_profile(full_data, full_size)) == (BC_METADATA_PROFILE_FULL));
    REQUIRE(static_cast<bool>(bc_metadata_identity(full_data, full_size) != 0));

    BCModule* profile_module = bc_module_create("profile_setter_fixture");
    REQUIRE((profile_module) != nullptr);
    REQUIRE(static_cast<bool>(bc_module_set_metadata_profile(profile_module, BC_METADATA_PROFILE_FULL)));
    REQUIRE((bc_module_metadata_profile(profile_module)) == (BC_METADATA_PROFILE_FULL));

    free(serialized);
    bc_module_destroy(restored);
    bc_module_destroy(module);
    bc_module_destroy(minimal);
    bc_module_destroy(full);
    bc_module_destroy(profile_module);
    ir_module_destroy(minimal_ir);
    ir_module_destroy(ir_module);
}

TEST_CASE("lazy_function_body_materialization") {
    IRModule* ir_module = ir_module_create("lazy_fixture");
    REQUIRE((ir_module) != nullptr);

    IRType* int_type = ir_type_create_primitive(IR_TYPE_I64);
    IRType* function_type = ir_type_create_function(int_type, nullptr, 0);
    REQUIRE((function_type) != nullptr);

    auto add_return_function = [&](const char* name, int64_t value) {
        IRFunction* function = ir_function_create(ir_module, name, function_type);
        REQUIRE((function) != nullptr);
        IRBasicBlock* entry = ir_block_create(function, "entry");
        REQUIRE((entry) != nullptr);
        function->entry_block = entry;
        IRValue* result = ir_value_create_const_int(value, IR_TYPE_I64);
        REQUIRE((result) != nullptr);
        IRInstruction* ret = ir_inst_create(IR_RET, int_type);
        REQUIRE((ret) != nullptr);
        ir_inst_add_operand(ret, result);
        ir_block_append_inst(entry, ret);
    };

    add_return_function("main", 1);
    add_return_function("coldHelper", 2);

    BCModule* module = bc_emit_lazy_module(ir_module, 0);
    REQUIRE((module) != nullptr);
    REQUIRE((module->func_table.count) == (2));
    const BCFuncDef* eager = bc_func_get(module, 0);
    const BCFuncDef* lazy = bc_func_get(module, 1);
    REQUIRE((eager) != nullptr);
    REQUIRE((lazy) != nullptr);
    REQUIRE((eager->reserved) == (BC_FUNC_BODY_READY));
    REQUIRE(static_cast<bool>(eager->code_size > 0));
    REQUIRE((eager->return_type) == (BC_TYPE_I64));
    REQUIRE((lazy->reserved) == (BC_FUNC_BODY_LAZY));
    REQUIRE((lazy->code_size) == (0));
    REQUIRE((lazy->return_type) == (BC_TYPE_I64));

    size_t serialized_size = 0;
    REQUIRE((bc_serialize(module, &serialized_size)) == nullptr);
    REQUIRE(static_cast<bool>(bc_materialize_function_body(module, module->retained_ir, 1)));
    lazy = bc_func_get(module, 1);
    REQUIRE((lazy) != nullptr);
    REQUIRE((lazy->reserved) == (BC_FUNC_BODY_READY));
    REQUIRE(static_cast<bool>(lazy->code_size > 0));

    bc_module_destroy(module);
    ir_module_destroy(ir_module);
}

