// test_cpp20_ir.cpp — Phase 9: smoke tests for ir_view.hpp
//
// Strategy: IR structs (IRType, IRValue, IRInstruction, IRBasicBlock,
//           IRFunction, IRModule) are fully-defined in ir.h (not opaque),
//           so we can construct zero-initialised instances on the stack
//           and exercise all view methods without calling the C IR API.
//
//           Only ir_module_destroy needs a stub (IRModuleGuard destructor).
//
// Build:
//   zig build test-cpp20-ir
// ---------------------------------------------------------------------------
#include <cstdio>
#include <cstring>
#include <cassert>
#include <string_view>
#include <utility>  // std::move

#include "vj/ir.hpp"
#include "vj/ir/ir.hpp"
// ---------- C++20 wrapper ---------------------------------------------------
#include "vj/ir_view.hpp"

// ---------- Minimal stubs ---------------------------------------------------
// Only ir_module_destroy is needed (called by IRModuleGuard destructor).
// The rest of the IR API is never called by the inline view methods.
void ir_module_destroy(IRModule* /*unused*/) { /* stub — no-op for tests */ }

// ---------- Tiny test harness -----------------------------------------------
static int s_pass = 0;
static int s_fail = 0;

#define TEST_ASSERT(cond, msg)                                           \
    do {                                                                 \
        if (cond) {                                                      \
            ++s_pass;                                                    \
        } else {                                                         \
            ++s_fail;                                                    \
            std::printf("  FAIL [%s:%d] %s\n", __FILE__, __LINE__, msg); \
        }                                                                \
    } while (0)

static void print_header(const char* name) {
    std::printf("\n--- %s ---\n", name);
}
static void print_summary() {
    std::printf("\nResults: %d total, %d passed, %d failed\n", s_pass + s_fail, s_pass, s_fail);
    if (s_fail) {
        std::printf("FAIL\n");
    } else {
        std::printf("PASS\n");
    }
}

// ===========================================================================
// Test group 1: IROpcodeEnum
// ===========================================================================
static void assert_opcode_names() {
    using vj::ir_opcode_has_side_effects;
    using vj::ir_opcode_is_terminator;
    using vj::ir_opcode_sv;
    using vj::IROpcodeEnum;

    // Spot-check a few names
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::Add) == "add", "Add sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::Mul) == "mul", "Mul sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::Call) == "call", "Call sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::Ret) == "ret", "Ret sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::RetVoid) == "ret_void", "RetVoid sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::Phi) == "phi", "Phi sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::StructGet) == "struct_get", "StructGet sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::VariantIs) == "variant_is", "VariantIs sv");
    TEST_ASSERT(ir_opcode_sv(IROpcodeEnum::Comment) == "comment", "Comment sv");

}

static void assert_opcode_terminators() {
    using vj::ir_opcode_has_side_effects;
    using vj::ir_opcode_is_terminator;
    using vj::IROpcodeEnum;
    TEST_ASSERT(ir_opcode_is_terminator(IROpcodeEnum::Ret), "Ret is terminator");
    TEST_ASSERT(ir_opcode_is_terminator(IROpcodeEnum::RetVoid), "RetVoid is terminator");
    TEST_ASSERT(ir_opcode_is_terminator(IROpcodeEnum::Jump), "Jump is terminator");
    TEST_ASSERT(ir_opcode_is_terminator(IROpcodeEnum::Branch), "Branch is terminator");
    TEST_ASSERT(ir_opcode_is_terminator(IROpcodeEnum::Throw), "Throw is terminator");
    TEST_ASSERT(!ir_opcode_is_terminator(IROpcodeEnum::Add), "Add not terminator");
    TEST_ASSERT(!ir_opcode_is_terminator(IROpcodeEnum::Call), "Call not terminator");
    TEST_ASSERT(!ir_opcode_is_terminator(IROpcodeEnum::Nop), "Nop not terminator");
}

static void assert_opcode_side_effects() {
    using vj::ir_opcode_has_side_effects;
    using vj::IROpcodeEnum;
    TEST_ASSERT(ir_opcode_has_side_effects(IROpcodeEnum::Store), "Store has side effects");
    TEST_ASSERT(ir_opcode_has_side_effects(IROpcodeEnum::Call), "Call has side effects");
    TEST_ASSERT(ir_opcode_has_side_effects(IROpcodeEnum::Throw), "Throw has side effects");
    TEST_ASSERT(!ir_opcode_has_side_effects(IROpcodeEnum::Add), "Add no side effects");
    TEST_ASSERT(!ir_opcode_has_side_effects(IROpcodeEnum::Load), "Load no side effects");
    TEST_ASSERT(!ir_opcode_has_side_effects(IROpcodeEnum::Phi), "Phi no side effects");
}

static void test_opcode_enum() {
    print_header("IROpcodeEnum");
    assert_opcode_names();
    assert_opcode_terminators();
    assert_opcode_side_effects();
}

// ===========================================================================
// Test group 2: IRTypeKindEnum
// ===========================================================================
static void test_typekind_enum() {
    print_header("IRTypeKindEnum");
    using vj::ir_typekind_is_float;
    using vj::ir_typekind_is_integer;
    using vj::ir_typekind_sv;
    using vj::IRTypeKindEnum;

    struct NameExpectation {
        IRTypeKindEnum kind;
        std::string_view name;
    };
    const NameExpectation names[] = {
        {IRTypeKindEnum::Void, "void"},       {IRTypeKindEnum::I64, "i64"},
        {IRTypeKindEnum::F32, "f32"},         {IRTypeKindEnum::Ptr, "ptr"},
        {IRTypeKindEnum::String, "string"},   {IRTypeKindEnum::Function, "function"},
    };
    for (const NameExpectation& expectation : names) {
        TEST_ASSERT(ir_typekind_sv(expectation.kind) == expectation.name, "type kind name");
    }

    const IRTypeKindEnum integer_kinds[] = {
        IRTypeKindEnum::I1, IRTypeKindEnum::I8, IRTypeKindEnum::I32, IRTypeKindEnum::I64,
    };
    for (IRTypeKindEnum const kind : integer_kinds) {
        TEST_ASSERT(ir_typekind_is_integer(kind), "integer kind classification");
    }
    const IRTypeKindEnum non_integer_kinds[] = {IRTypeKindEnum::F64, IRTypeKindEnum::Ptr};
    for (IRTypeKindEnum const kind : non_integer_kinds) {
        TEST_ASSERT(!ir_typekind_is_integer(kind), "non-integer kind classification");
    }

    const IRTypeKindEnum float_kinds[] = {IRTypeKindEnum::F32, IRTypeKindEnum::F64};
    for (IRTypeKindEnum const kind : float_kinds) {
        TEST_ASSERT(ir_typekind_is_float(kind), "float kind classification");
    }
    const IRTypeKindEnum non_float_kinds[] = {IRTypeKindEnum::I64, IRTypeKindEnum::Void};
    for (IRTypeKindEnum const kind : non_float_kinds) {
        TEST_ASSERT(!ir_typekind_is_float(kind), "non-float kind classification");
    }
}

// ===========================================================================
// Test group 3: IRValueKindEnum
// ===========================================================================
static void test_valuekind_enum() {
    print_header("IRValueKindEnum");
    using vj::ir_valuekind_sv;
    using vj::IRValueKindEnum;

    TEST_ASSERT(ir_valuekind_sv(IRValueKindEnum::Undef) == "undef", "Undef sv");
    TEST_ASSERT(ir_valuekind_sv(IRValueKindEnum::Register) == "register", "Register sv");
    TEST_ASSERT(ir_valuekind_sv(IRValueKindEnum::Constant) == "constant", "Constant sv");
    TEST_ASSERT(ir_valuekind_sv(IRValueKindEnum::Global) == "global", "Global sv");
    TEST_ASSERT(ir_valuekind_sv(IRValueKindEnum::Function) == "function", "Function sv");
    TEST_ASSERT(ir_valuekind_sv(IRValueKindEnum::BasicBlock) == "basic_block", "BasicBlock sv");
    TEST_ASSERT(ir_valuekind_sv(IRValueKindEnum::Argument) == "argument", "Argument sv");
}

// ===========================================================================
// Test group 4: IRTypeView — stack-constructed IRType
// ===========================================================================
static void assert_type_view_flags(vj::IRTypeView const& view, bool expected_void,
                                   bool expected_integer, bool expected_float,
                                   bool expected_pointer, std::string_view expected_kind) {
    TEST_ASSERT(static_cast<bool>(view), "type view is true");
    TEST_ASSERT(view.is_void() == expected_void, "type view void flag");
    TEST_ASSERT(view.is_integer() == expected_integer, "type view integer flag");
    TEST_ASSERT(view.is_float() == expected_float, "type view float flag");
    TEST_ASSERT(view.is_pointer() == expected_pointer, "type view pointer flag");
    TEST_ASSERT(view.kind_sv() == expected_kind, "type view kind");
}

static void test_type_view() {
    print_header("IRTypeView");
    using vj::IRTypeView;

    // Null view
    IRTypeView const null_view;
    TEST_ASSERT(!null_view, "null view is false");
    TEST_ASSERT(null_view.raw() == nullptr, "null view raw is null");
    TEST_ASSERT(null_view.kind_sv() == "<null>", "null view kind_sv");

    // void type
    IRType void_type{};
    void_type.kind = IR_TYPE_VOID;
    IRTypeView const v(&void_type);
    assert_type_view_flags(v, true, false, false, false, "void");

    // i64 type
    IRType i64_type{};
    i64_type.kind = IR_TYPE_I64;
    IRTypeView const iv(&i64_type);
    assert_type_view_flags(iv, false, true, false, false, "i64");

    // f32 type
    IRType f32_type{};
    f32_type.kind = IR_TYPE_F32;
    IRTypeView const fv(&f32_type);
    assert_type_view_flags(fv, false, false, true, false, "f32");

    // ptr type
    IRType ptr_type{};
    ptr_type.kind = IR_TYPE_PTR;
    IRTypeView const pv(&ptr_type);
    assert_type_view_flags(pv, false, false, false, true, "ptr");

    IRType struct_type{};
    struct_type.kind = IR_TYPE_STRUCT;
    IRType* fields[] = {&i64_type, &f32_type};
    struct_type.struct_type.field_types = fields;
    char* field_names[] = {const_cast<char*>("left"), const_cast<char*>("right")};
    struct_type.struct_type.field_names = field_names;
    struct_type.struct_type.field_count = 2;
    IRTypeView const sv(&struct_type);
    TEST_ASSERT(sv.struct_fields().size() == 2, "struct type field span size");
    TEST_ASSERT(sv.struct_field_names().size() == 2, "struct field name span size");

    IRType array_type{};
    array_type.kind = IR_TYPE_ARRAY;
    array_type.array.element_type = &i64_type;
    array_type.array.length = 4;
    TEST_ASSERT(IRTypeView{&array_type}.array_length() == 4, "array type length");
    TEST_ASSERT(IRTypeView{&array_type}.array_element_type().kind() ==
                    vj::IRTypeKindEnum::I64,
                "array element type view");
    Type semantic_type{};
    array_type.semantic_type = &semantic_type;
    TEST_ASSERT(IRTypeView{&array_type}.semantic_type() == &semantic_type,
                "semantic type view");
    array_type.metadata_kind = 3;
    array_type.metadata_visibility = 2;
    array_type.metadata_declaration = &semantic_type;
    array_type.metadata_owner_declaration = &semantic_type;
    TEST_ASSERT(IRTypeView{&array_type}.metadata_kind() == 3,
                "metadata kind view");
    TEST_ASSERT(IRTypeView{&array_type}.metadata_visibility() == 2,
                "metadata visibility view");
    TEST_ASSERT(IRTypeView{&array_type}.metadata_declaration() == &semantic_type,
                "metadata declaration view");
    TEST_ASSERT(IRTypeView{&array_type}.metadata_owner_declaration() == &semantic_type,
                "metadata owner declaration view");
    TEST_ASSERT(pv.pointee_type().raw() == nullptr, "null pointer type pointee");
}

// ===========================================================================
// Test group 5: IRValueView — stack-constructed IRValue
// ===========================================================================
static void assert_register_value_view(vj::IRValueView const& view) {
    TEST_ASSERT(static_cast<bool>(view), "register view is true");
    TEST_ASSERT(view.id() == 42, "register id == 42");
    TEST_ASSERT(view.name() == "x42", "register name == x42");
    TEST_ASSERT(view.is_register(), "is_register");
    TEST_ASSERT(!view.is_constant(), "not is_constant");
    TEST_ASSERT(!view.is_undef(), "not is_undef");
    TEST_ASSERT(view.type().is_integer(), "register type is integer");
}

static void assert_constant_value_view(vj::IRValueView const& view) {
    TEST_ASSERT(view.is_constant(), "is_constant");
    TEST_ASSERT(!view.is_register(), "not is_register");
    TEST_ASSERT(view.name().empty(), "constant name empty");
}

static void test_value_view() {
    print_header("IRValueView");
    using vj::IRValueView;

    // Null view
    IRValueView const null_view;
    TEST_ASSERT(!null_view, "null view is false");
    TEST_ASSERT(null_view.id() == 0, "null view id == 0");
    TEST_ASSERT(null_view.name().empty(), "null view name empty");

    // Register value
    IRType i32_type{};
    i32_type.kind = IR_TYPE_I32;

    IRValue reg_val{};
    reg_val.kind = IR_VALUE_REGISTER;
    reg_val.id = 42;
    reg_val.name = const_cast<char*>("x42");
    reg_val.type = &i32_type;

    IRValueView const rv(&reg_val);
    assert_register_value_view(rv);

    // Constant value
    IRValue const_val{};
    const_val.kind = IR_VALUE_CONSTANT;
    const_val.id = 1;
    const_val.name = nullptr;
    const_val.type = &i32_type;
    const_val.constant.i = 17;

    IRValueView const cv(&const_val);
    assert_constant_value_view(cv);
    TEST_ASSERT(cv.constant_int() == 17, "constant integer view");

    IRType f64_type{};
    f64_type.kind = IR_TYPE_F64;
    IRValue float_val{};
    float_val.kind = IR_VALUE_CONSTANT;
    float_val.type = &f64_type;
    float_val.constant.f = 3.5;
    IRValueView const fv(&float_val);
    TEST_ASSERT(fv.constant_float() == 3.5, "constant floating-point view");

    IRBasicBlock value_block{};
    IRValue block_val{};
    block_val.kind = IR_VALUE_BASIC_BLOCK;
    block_val.bb.block = &value_block;
    TEST_ASSERT(fv.basic_block().raw() == nullptr, "non-block value has no block view");
    TEST_ASSERT(IRValueView{&block_val}.basic_block().raw() == &value_block,
                 "basic-block value view");

    IRValue argument_val{};
    argument_val.kind = IR_VALUE_ARGUMENT;
    argument_val.arg.index = 7;
    TEST_ASSERT(IRValueView{&argument_val}.argument_index() == 7,
                 "argument index view");

    // Undef value
    IRValue undef_val{};
    undef_val.kind = IR_VALUE_UNDEF;
    IRValueView const uv(&undef_val);
    TEST_ASSERT(uv.is_undef(), "is_undef");
}

// ===========================================================================
// Test group 6: IRInstructionView — stack-constructed IRInstruction
// ===========================================================================
static void assert_add_instruction_view() {
    using vj::IRInstructionView;
    IRType i64_type{};
    i64_type.kind = IR_TYPE_I64;

    IRValue lhs{};
    IRValue rhs{};
    IRValue res{};
    lhs.kind = IR_VALUE_REGISTER;
    lhs.id = 1;
    lhs.type = &i64_type;
    rhs.kind = IR_VALUE_REGISTER;
    rhs.id = 2;
    rhs.type = &i64_type;
    res.kind = IR_VALUE_REGISTER;
    res.id = 3;
    res.type = &i64_type;

    IRInstruction add_inst{};
    add_inst.operands = add_inst.operands_inline;
    add_inst.opcode = IR_ADD;
    add_inst.type = &i64_type;
    add_inst.result = &res;
    add_inst.operands[0] = &lhs;
    add_inst.operands[1] = &rhs;
    add_inst.operand_count = 2;

    IRInstructionView const iv(&add_inst);
    TEST_ASSERT(!!iv, "add view is true");
    add_inst.debug_loc.line = 42;
    TEST_ASSERT(iv.debug_line() == 42, "debug line view");
    TEST_ASSERT(iv.opcode_sv() == "add", "add opcode_sv");
    TEST_ASSERT(!iv.is_terminator(), "add not terminator");
    TEST_ASSERT(!iv.has_side_effects(), "add no side effects");
    TEST_ASSERT(iv.operand_count() == 2, "add operand_count == 2");
    auto const operands = iv.operands();
    TEST_ASSERT(operands.size() == 2, "operands span size == 2");
    TEST_ASSERT(operands[0] == &lhs, "operands span[0] points at lhs");
    TEST_ASSERT(operands[1] == &rhs, "operands span[1] points at rhs");
    TEST_ASSERT(iv.operand(0).id() == 1, "operand(0) id == 1");
    TEST_ASSERT(iv.operand(1).id() == 2, "operand(1) id == 2");
    TEST_ASSERT(iv.result().id() == 3, "result id == 3");
    add_inst.secondary_result = &rhs;
    TEST_ASSERT(iv.secondary_result().raw() == &rhs, "secondary result view");
    TEST_ASSERT(iv.operand(99).raw() == nullptr, "out-of-bounds operand -> null");

    IRInstruction definition{};
    definition.opcode = IR_LOAD_CAPTURE;
    lhs.reg.def = &definition;
    TEST_ASSERT(vj::IRValueView{&lhs}.definition().raw() == &definition,
                "register definition view");

    add_inst.call.function = &lhs;
    TEST_ASSERT(iv.call_function().raw() == &lhs, "call function view");

    IRBasicBlock true_block{};
    IRBasicBlock false_block{};
    add_inst.branch.condition = &lhs;
    add_inst.branch.true_block = &true_block;
    add_inst.branch.false_block = &false_block;
    add_inst.parent = &true_block;
    TEST_ASSERT(iv.branch_condition().raw() == &lhs, "branch condition view");
    TEST_ASSERT(iv.branch_true_block().raw() == &true_block, "branch true block view");
    TEST_ASSERT(iv.branch_false_block().raw() == &false_block, "branch false block view");
    TEST_ASSERT(iv.parent_block().raw() == &true_block, "parent block view");

    IRValue* call_args[] = {&lhs, &rhs};
    add_inst.call.args = call_args;
    add_inst.call.arg_count = 2;
    TEST_ASSERT(iv.call_arguments().size() == 2, "call argument span size");

    add_inst.interface_call.args = call_args;
    add_inst.interface_call.arg_count = 2;
    add_inst.interface_call.receiver = &lhs;
    add_inst.interface_call.interface_id = &lhs;
    add_inst.interface_call.method_index = &rhs;
    add_inst.interface_call.result_is_dynamic_abi = true;
    TEST_ASSERT(iv.interface_call_receiver().raw() == &lhs,
                "interface call receiver view");
    TEST_ASSERT(iv.interface_call_interface_id().raw() == &lhs,
                "interface call interface id view");
    TEST_ASSERT(iv.interface_call_method_index().raw() == &rhs,
                "interface call method index view");
    TEST_ASSERT(iv.interface_call_result_is_dynamic_abi(),
                "interface call dynamic ABI view");
    add_inst.interface_wrap.methods = call_args;
    add_inst.interface_wrap.method_count = 2;
    add_inst.interface_wrap.concrete = &lhs;
    add_inst.interface_wrap.interface_id = &rhs;
    TEST_ASSERT(iv.interface_wrap_concrete().raw() == &lhs, "interface wrap concrete view");
    TEST_ASSERT(iv.interface_wrap_interface_id().raw() == &rhs,
                "interface wrap interface id view");
    TEST_ASSERT(iv.interface_wrap_method_count() == 2, "interface wrap method count view");
    TEST_ASSERT(iv.interface_call_arguments().size() == 2,
                "interface call argument span size");
    TEST_ASSERT(iv.interface_wrap_methods().size() == 2, "interface wrap method span size");
}

static void assert_special_instruction_views() {
    using vj::IRInstructionView;

    IRInstruction ret_inst{};
    ret_inst.opcode = IR_RET;
    ret_inst.operand_count = 0;

    IRInstructionView const rv(&ret_inst);
    TEST_ASSERT(rv.is_terminator(), "ret is terminator");
    TEST_ASSERT(rv.has_side_effects(), "ret has side effects");
    TEST_ASSERT(rv.opcode_sv() == "ret", "ret opcode_sv");

    // STORE instruction (side effects, not terminator)
    IRInstruction store_inst{};
    store_inst.opcode = IR_STORE;
    store_inst.operand_count = 0;

    IRInstructionView const sv(&store_inst);
    TEST_ASSERT(!sv.is_terminator(), "store not terminator");
    TEST_ASSERT(sv.has_side_effects(), "store has side effects");
}

static void test_instruction_view() {
    print_header("IRInstructionView");
    using vj::IRInstructionView;
    IRInstructionView const null_view;
    TEST_ASSERT(!null_view, "null view is false");
    TEST_ASSERT(null_view.operand_count() == 0, "null operand_count == 0");
    TEST_ASSERT(null_view.operands().empty(), "null operands span is empty");
    TEST_ASSERT(!null_view.is_terminator(), "null not terminator");
    TEST_ASSERT(null_view.opcode_sv() == "<null>", "null opcode_sv");
    assert_add_instruction_view();
    assert_special_instruction_views();
}

// ===========================================================================
// Test group 7: IRBlockView — stack-constructed IRBasicBlock
// ===========================================================================
static void assert_entry_block_view(vj::IRBlockView const& view, IRInstruction const* instruction) {
    TEST_ASSERT(static_cast<bool>(view), "block view is true");
    TEST_ASSERT(view.id() == 7, "block id == 7");
    TEST_ASSERT(view.name() == "entry", "block name == entry");
    TEST_ASSERT(view.instruction_count() == 1, "block instruction count == 1");
    TEST_ASSERT(!view.is_empty(), "block not empty");
    TEST_ASSERT(view.predecessor_count() == 0, "block predecessor count == 0");
    TEST_ASSERT(view.successor_count() == 1, "block successor count == 1");
    TEST_ASSERT(view.predecessors().empty(), "block predecessor span is empty");
    TEST_ASSERT(view.first_instruction().raw() == instruction, "first instruction");
    TEST_ASSERT(view.last_instruction().raw() == instruction, "last instruction");
    TEST_ASSERT(!view.next(), "no next block");
}

static void test_block_view() {
    print_header("IRBlockView");
    using vj::IRBlockView;

    // Null view
    IRBlockView const null_view;
    TEST_ASSERT(!null_view, "null view is false");
    TEST_ASSERT(null_view.id() == 0, "null id == 0");
    TEST_ASSERT(null_view.name().empty(), "null name empty");
    TEST_ASSERT(null_view.instruction_count() == 0, "null inst count == 0");
    TEST_ASSERT(null_view.is_empty(), "null is_empty");

    // Entry block with one instruction
    IRInstruction inst1{};
    inst1.opcode = IR_NOP;
    inst1.next = nullptr;
    inst1.prev = nullptr;

    IRBasicBlock block{};
    block.id = 7;
    block.name = const_cast<char*>("entry");
    block.first_inst = &inst1;
    block.last_inst = &inst1;
    block.inst_count = 1;
    block.pred_count = 0;
    block.succ_count = 1;
    IRBasicBlock* successors[] = {&block};
    block.successors = successors;
    TEST_ASSERT(vj::IRBlockView{&block}.successors().size() == 1,
                "block successor span exposes count");

    IRBlockView const bv(&block);
    assert_entry_block_view(bv, &inst1);
}

// ===========================================================================
// Test group 8: IRFunctionView — stack-constructed IRFunction
// ===========================================================================
static void create_regular_function(IRBasicBlock* entry, IRFunction* fn) {
    entry->id = 0;
    entry->name = const_cast<char*>("entry");
    fn->name = const_cast<char*>("my_func");
    fn->param_count = 2;
    fn->block_count = 3;
    fn->local_count = 5;
    fn->entry_block = entry;
    fn->first_block = entry;
    fn->is_declaration = false;
    fn->is_external = false;
    fn->is_closure = false;
    fn->capture_count = 0;
    fn->next = nullptr;
}

static void assert_regular_function_view() {
    using vj::IRFunctionView;
    IRBasicBlock entry{};
    IRFunction fn{};
    create_regular_function(&entry, &fn);

    IRFunctionView const fv(&fn);
    TEST_ASSERT(!!fv, "fn view is true");
    TEST_ASSERT(fv.name() == "my_func", "fn name");
    TEST_ASSERT(fv.param_count() == 2, "fn param_count == 2");
    TEST_ASSERT(fv.block_count() == 3, "fn block_count == 3");
    TEST_ASSERT(fv.local_count() == 5, "fn local_count == 5");
    TEST_ASSERT(!fv.is_declaration(), "not declaration");
    TEST_ASSERT(!fv.is_external(), "not external");
    TEST_ASSERT(!fv.is_closure(), "not closure");
    TEST_ASSERT(fv.capture_count() == 0, "capture_count == 0");
    TEST_ASSERT(fv.entry_block().raw() == &entry, "entry_block ptr");
    TEST_ASSERT(fv.first_block().raw() == &entry, "first_block ptr");
    TEST_ASSERT(!fv.next(), "no next function");
}

static void assert_special_function_views() {
    using vj::IRFunctionView;
    IRFunction ext_fn{};
    ext_fn.name = const_cast<char*>("printf");
    ext_fn.is_declaration = true;
    ext_fn.is_external = true;
    ext_fn.is_closure = false;
    ext_fn.capture_count = 0;
    ext_fn.param_count = 1;
    ext_fn.block_count = 0;

    IRFunctionView const ev(&ext_fn);
    TEST_ASSERT(ev.is_declaration(), "ext is declaration");
    TEST_ASSERT(ev.is_external(), "ext is external");
    TEST_ASSERT(!ev.is_closure(), "ext not closure");

    // Closure
    IRFunction closure{};
    closure.name = const_cast<char*>("<lambda>");
    closure.is_closure = true;
    closure.capture_count = 3;
    closure.is_declaration = false;
    closure.is_external = false;
    closure.param_count = 1;
    closure.block_count = 1;

    IRFunctionView const cv(&closure);
    TEST_ASSERT(cv.is_closure(), "closure is_closure");
    TEST_ASSERT(cv.capture_count() == 3, "closure capture_count == 3");
}

static void test_function_view() {
    print_header("IRFunctionView");
    using vj::IRFunctionView;
    IRFunctionView const null_view;
    TEST_ASSERT(!null_view, "null view is false");
    TEST_ASSERT(null_view.name().empty(), "null name empty");
    TEST_ASSERT(null_view.block_count() == 0, "null block_count == 0");
    assert_regular_function_view();
    assert_special_function_views();
}

static void test_ir_instruction_model() {
    print_header("IRInstructionModel");
    IRValue constant{};
    constant.kind = IR_VALUE_CONSTANT;
    IRInstruction copy{};
    copy.opcode = IR_COPY;
    copy.operands = copy.operands_inline;
    copy.operand_count = 1;
    copy.operands_inline[0] = &constant;

    vj::ir::IRInstructionModel const model(&copy);
    TEST_ASSERT(model.opcode() == IR_COPY, "model opcode uses typed instruction view");
    TEST_ASSERT(std::holds_alternative<vj::ir::IRConst>(model.as_variant()),
                "model variant uses typed operand view");
}

static void test_ir_payload_views() {
    print_header("IR payload views");
    IRBasicBlock try_begin{};
    IRBasicBlock try_end{};
    IRBasicBlock catch_block{};
    IRBasicBlock catch_body{};
    IRType catch_type{};
    IRBasicBlock* catch_blocks[] = {&catch_block};
    IRType* catch_types[] = {&catch_type};
    IRBasicBlock* catch_bodies[] = {&catch_body};

    IRExceptionHandler handler{};
    handler.try_begin = &try_begin;
    handler.try_end = &try_end;
    handler.catch_blocks = catch_blocks;
    handler.catch_types = catch_types;
    handler.catch_count = 1;
    handler.catch_body_blocks = catch_bodies;
    handler.catch_body_count = 1;
    IRExceptionHandler* handler_ptrs[] = {&handler};
    IRExceptionTable table{};
    table.handlers = handler_ptrs;
    table.handler_count = 1;

    IRDefaultValue defaults[1]{};
    IRType return_type{};
    return_type.kind = IR_TYPE_I64;
    IRType function_type{};
    function_type.kind = IR_TYPE_FUNCTION;
    function_type.function.return_type = &return_type;
    IRFunction fn{};
    fn.type = &function_type;
    fn.exception_table = &table;
    fn.default_values = defaults;
    fn.default_value_count = 1;
    vj::IRFunctionView const fv(&fn);
    TEST_ASSERT(fv.default_values().size() == 1, "function default value span");
    TEST_ASSERT(fv.exception_table().handlers().size() == 1,
                "function exception table handler span");
    TEST_ASSERT(fv.type().function_return_type().raw() == &return_type,
                "function return type view");

    auto const handler_view = vj::IRExceptionHandlerView{&handler};
    TEST_ASSERT(handler_view.try_begin().raw() == &try_begin, "exception try begin view");
    TEST_ASSERT(handler_view.catch_blocks().size() == 1 &&
                    handler_view.catch_types().size() == 1 &&
                    handler_view.catch_body_blocks().size() == 1,
                "exception payload spans");

    char const string_data[] = "payload";
    IRValue string_value{};
    string_value.kind = IR_VALUE_CONSTANT;
    string_value.constant.str = const_cast<char*>(string_data);
    string_value.constant.str_len = sizeof(string_data) - 1;
    auto const value_view = vj::IRValueView{&string_value};
    TEST_ASSERT(value_view.constant_string() == "payload", "constant string view");
    TEST_ASSERT(value_view.constant_string_length() == 7, "constant string length view");
}

// ===========================================================================
// Test group 9: IRModuleView — stack-constructed IRModule
// ===========================================================================
static void test_module_view() {
    print_header("IRModuleView");
    using vj::IRModuleView;

    // Null view
    IRModuleView const null_view;
    TEST_ASSERT(!null_view, "null view is false");
    TEST_ASSERT(null_view.name().empty(), "null name empty");
    TEST_ASSERT(null_view.function_count() == 0, "null function_count == 0");

    // Module with metadata
    IRModule mod{};
    mod.name = const_cast<char*>("test_module");
    mod.function_count = 5;
    mod.global_count = 2;
    mod.string_count = 8;
    mod.type_count = 3;
    mod.first_function = nullptr;
    mod.next_value_id = 100;
    mod.next_block_id = 20;

    IRModuleView const mv(&mod);
    TEST_ASSERT(!!mv, "mod view is true");
    TEST_ASSERT(mv.name() == "test_module", "mod name");
    TEST_ASSERT(mv.function_count() == 5, "function_count == 5");
    TEST_ASSERT(mv.global_count() == 2, "global_count == 2");
    TEST_ASSERT(mv.string_count() == 8, "string_count == 8");
    TEST_ASSERT(mv.type_count() == 3, "type_count == 3");
    TEST_ASSERT(mv.next_value_id() == 100, "next_value_id == 100");
    TEST_ASSERT(mv.next_block_id() == 20, "next_block_id == 20");
    TEST_ASSERT(!mv.first_function(), "first_function is null");
}

// ===========================================================================
// Test group 10: IRModuleGuard — RAII lifecycle
// ===========================================================================
static void assert_module_guard_moves_and_releases() {
    using vj::IRModuleGuard;
    IRModule fake_mod{};
    fake_mod.name = const_cast<char*>("moved");
    fake_mod.function_count = 0;
    fake_mod.global_count = 0;
    fake_mod.string_count = 0;
    fake_mod.type_count = 0;
    fake_mod.first_function = nullptr;
    fake_mod.next_value_id = 0;
    fake_mod.next_block_id = 0;

    IRModuleGuard g2{&fake_mod};
    TEST_ASSERT(!!g2, "g2 is true");
    TEST_ASSERT(g2.raw() == &fake_mod, "g2.raw() == &fake_mod");
    TEST_ASSERT(g2.view().name() == "moved", "g2.view().name");

    IRModuleGuard g3{std::move(g2)};
    TEST_ASSERT(!!g3, "g3 owns after move");
    TEST_ASSERT(g3.raw() == &fake_mod, "g3.raw() == &fake_mod");

    // Move assignment
    IRModuleGuard g4;
    g4 = std::move(g3);
    TEST_ASSERT(!!g4, "g4 owns after move assign");

    // release() — should not call ir_module_destroy
    IRModule fake2{};
    fake2.name = const_cast<char*>("released");
    fake2.function_count = 1;
    IRModuleGuard g5{&fake2};
    IRModule const* raw = g5.release();
    TEST_ASSERT(!g5, "g5 null after release");
    TEST_ASSERT(raw == &fake2, "release returns original ptr");
    // g5 destroyed here — destructor should not double-free because ptr_ is null
    // g4 destroyed here — calls ir_module_destroy(&fake_mod) → stub no-op
}

static void test_module_guard() {
    print_header("IRModuleGuard");
    using vj::IRModuleGuard;
    IRModuleGuard const g0;
    TEST_ASSERT(!g0, "default guard is false");
    TEST_ASSERT(g0.raw() == nullptr, "default guard raw is null");
    TEST_ASSERT(!g0.view(), "default guard view is false");
    IRModuleGuard const g1{nullptr};
    TEST_ASSERT(!g1, "null-ptr guard is false");
    assert_module_guard_moves_and_releases();
}

// ===========================================================================
// Test group 11: IR instruction visitor dispatch
// ===========================================================================
static void test_instruction_visitor() {
    print_header("IRInstructionVisitor");

    // Null instruction should still dispatch safely.
    vj::IRInstructionView const null_view;
    int null_count = 0;
    auto null_name = vj::ir_visit_instruction(
        null_view,
        [&null_count](vj::IROpcodeEnum op, const vj::IRInstructionView& inst) -> std::string_view {
            ++null_count;
            TEST_ASSERT(!inst, "null visitor receives null inst");
            return vj::ir_opcode_sv(op);
        });
    TEST_ASSERT(null_count == 1, "null visitor called once");
    TEST_ASSERT(null_name == "nop", "null visitor fallback opcode");

    // Concrete instruction dispatch.
    IRInstruction add_inst{};
    add_inst.opcode = IR_ADD;
    vj::IRInstructionView const add_view(&add_inst);

    int add_count = 0;
    auto add_name = vj::ir_visit_instruction(
        add_view,
        [&add_count](vj::IROpcodeEnum op, const vj::IRInstructionView& inst) -> std::string_view {
            ++add_count;
            TEST_ASSERT(!!inst, "add visitor receives non-null inst");
            TEST_ASSERT(op == vj::IROpcodeEnum::Add, "add visitor opcode");
            return inst.opcode_sv();
        });
    TEST_ASSERT(add_count == 1, "add visitor called once");
    TEST_ASSERT(add_name == "add", "add visitor returns opcode string");

    // Another opcode to ensure switch coverage path works.
    IRInstruction ret_inst{};
    ret_inst.opcode = IR_RET;
    vj::IRInstructionView const ret_view(&ret_inst);

    bool saw_terminator = false;
    vj::ir_visit_instruction(
        ret_view, [&saw_terminator](vj::IROpcodeEnum op, const vj::IRInstructionView& inst) -> int {
            TEST_ASSERT(op == vj::IROpcodeEnum::Ret, "ret visitor opcode");
            saw_terminator = inst.is_terminator();
            return 0;
        });
    TEST_ASSERT(saw_terminator, "ret visitor sees terminator");
}

// ===========================================================================
// main
// ===========================================================================
int main() {
    std::printf("Phase 9: ir_view.hpp smoke tests\n");

    test_opcode_enum();
    test_typekind_enum();
    test_valuekind_enum();
    test_type_view();
    test_value_view();
    test_instruction_view();
    test_block_view();
    test_function_view();
    test_ir_instruction_model();
    test_ir_payload_views();
    test_module_view();
    test_module_guard();
    test_instruction_visitor();

    print_summary();
    return s_fail ? 1 : 0;
}
