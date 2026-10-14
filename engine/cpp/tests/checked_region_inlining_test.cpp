#include "vj/checked_region_inlining.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

using namespace vj::engine::cpp;

static VjCppScalarCfgInstruction instruction(std::uint32_t opcode,
    std::uint32_t result, std::uint32_t type) {
    VjCppScalarCfgInstruction value{};
    value.opcode = opcode;
    value.result = result;
    value.result_type = type;
    return value;
}

static CheckedFunctionTables branching_callee() {
    CheckedFunctionTables function;
    function.descriptor.value_count = 5;
    function.descriptor.local_count = 1;
    function.descriptor.entry_block = 0;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.parameters = {{0, VJ_CPP_SCALAR_INT, 0}};
    function.value_type_roots.assign(5, 1);

    auto load = instruction(VJ_CPP_OPCODE_LOAD_LOCAL, 1, VJ_CPP_SCALAR_INT);
    load.local_slot = 0;
    auto first = instruction(VJ_CPP_OPCODE_INT_CONSTANT, 2, VJ_CPP_SCALAR_INT);
    first.immediate = 1;
    auto second = instruction(VJ_CPP_OPCODE_INT_CONSTANT, 3, VJ_CPP_SCALAR_INT);
    second.immediate = 2;
    auto phi = instruction(VJ_CPP_OPCODE_PHI, 4, VJ_CPP_SCALAR_INT);
    phi.first_phi_input = 0;
    phi.phi_input_count = 2;
    function.instructions = {load, first, second, phi};
    function.phi_inputs = {{1, 2}, {2, 3}};
    function.blocks = {
        {0, 0, 1, {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, 1, 1, 2, VJ_CPP_SCALAR_INT, 0}},
        {1, 1, 1, {VJ_CPP_TERMINATOR_BRANCH, 0, 3, 0, VJ_CPP_SCALAR_INT, 0}},
        {2, 2, 1, {VJ_CPP_TERMINATOR_BRANCH, 0, 3, 0, VJ_CPP_SCALAR_INT, 0}},
        {3, 3, 1, {VJ_CPP_TERMINATOR_RETURN, 4, 0, 0, VJ_CPP_SCALAR_INT, 0}},
    };
    return function;
}

static CheckedFunctionTables direct_leaf(std::uint32_t target) {
    CheckedFunctionTables function;
    function.descriptor.value_count = 2;
    function.descriptor.entry_block = 0;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.value_type_roots.assign(2, 1);
    auto identity = instruction(VJ_CPP_OPCODE_FUNCTION_ID, 0, VJ_CPP_SCALAR_FUNCTION);
    identity.target_function = target; identity.immediate = target;
    auto call = instruction(VJ_CPP_OPCODE_CALL_DIRECT, 1, VJ_CPP_SCALAR_INT);
    call.left = 0; call.target_function = target;
    function.instructions = {identity, call};
    function.blocks = {{0, 0, 2, {VJ_CPP_TERMINATOR_RETURN, 1, 0, 0, VJ_CPP_SCALAR_INT, 0}}};
    return function;
}

static CheckedFunctionTables constant_leaf() {
    CheckedFunctionTables function;
    function.descriptor.value_count = 1;
    function.descriptor.entry_block = 0;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.value_type_roots.assign(1, 1);
    auto constant = instruction(VJ_CPP_OPCODE_INT_CONSTANT, 0, VJ_CPP_SCALAR_INT);
    constant.immediate = 7;
    function.instructions = {constant};
    function.blocks = {{0, 0, 1, {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}}};
    return function;
}

static CheckedFunctionTables multiple_return() {
    CheckedFunctionTables function;
    function.descriptor.value_count = 3;
    function.descriptor.entry_block = 0;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.value_type_roots.assign(3, 1);
    auto first = instruction(VJ_CPP_OPCODE_INT_CONSTANT, 0, VJ_CPP_SCALAR_INT); first.immediate = 1;
    auto second = instruction(VJ_CPP_OPCODE_INT_CONSTANT, 1, VJ_CPP_SCALAR_INT); second.immediate = 2;
    auto condition = instruction(VJ_CPP_OPCODE_BOOL_CONSTANT, 2, VJ_CPP_SCALAR_BOOL); condition.immediate = 1;
    function.instructions = {condition, first, second};
    function.blocks = {
        {0, 0, 1, {VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH, 2, 1, 2, VJ_CPP_SCALAR_INT, 0}},
        {1, 1, 1, {VJ_CPP_TERMINATOR_RETURN, 0, 0, 0, VJ_CPP_SCALAR_INT, 0}},
        {2, 2, 1, {VJ_CPP_TERMINATOR_RETURN, 1, 0, 0, VJ_CPP_SCALAR_INT, 0}},
    };
    return function;
}

int main() {
    auto callee = branching_callee();
    const auto plan = checked_region_inline_plan(callee);
    assert(plan && plan->blocks.size() == 4 && plan->return_block == 3);

    CheckedFunctionTables caller;
    caller.descriptor.value_count = 3;
    caller.descriptor.entry_block = 0;
    caller.descriptor.result_type = VJ_CPP_SCALAR_INT;
    caller.value_type_roots.assign(3, 1);
    auto identity = instruction(VJ_CPP_OPCODE_FUNCTION_ID, 0, VJ_CPP_SCALAR_FUNCTION);
    identity.target_function = 1;
    identity.immediate = 1;
    auto call = instruction(VJ_CPP_OPCODE_CALL_DIRECT, 1, VJ_CPP_SCALAR_INT);
    call.left = 0;
    call.target_function = 1;
    call.call_argument_count = 1;
    caller.instructions = {identity, call};
    caller.call_arguments = {{0}};
    caller.blocks = {{0, 0, 2, {VJ_CPP_TERMINATOR_RETURN, 1, 0, 0, VJ_CPP_SCALAR_INT, 0}}};

    assert(checked_region_inline_call(caller, 1, callee, *plan));
    assert(caller.blocks.size() == 6);
    assert(caller.instructions.size() == 4);
    assert(caller.blocks.back().terminator.kind == VJ_CPP_TERMINATOR_RETURN);

    auto unauthenticated = caller;
    // The rewritten caller no longer contains the original callsite; construct
    // a minimal direct call without its dominating FunctionId.
    unauthenticated.instructions = {call};
    unauthenticated.blocks = {{0, 0, 1, {VJ_CPP_TERMINATOR_RETURN, 1, 0, 0, VJ_CPP_SCALAR_INT, 0}}};
    unauthenticated.descriptor.value_count = 2;
    unauthenticated.value_type_roots.assign(2, 1);
    std::vector<CheckedFunctionTables> unauthenticated_program;
    unauthenticated_program.push_back(std::move(unauthenticated));
    unauthenticated_program.push_back(callee);
    assert(fold_checked_region_inlines(unauthenticated_program) == 0);

    auto cyclic = callee;
    cyclic.blocks[1].terminator.first_block = 1;
    assert(!checked_region_inline_plan(cyclic));

    // A synchronous call graph is rewritten transitively. The wrapper calls
    // the leaf, and the top-level caller must not retain either direct edge.
    auto leaf = constant_leaf();
    auto wrapper = direct_leaf(2);
    auto top = direct_leaf(1);
    std::vector<CheckedFunctionTables> chain;
    chain.push_back(std::move(top));
    chain.push_back(std::move(wrapper));
    chain.push_back(std::move(leaf));
    assert(fold_checked_region_inlines(chain) >= 2);
    for (const auto& op : chain[0].instructions) assert(op.opcode != VJ_CPP_OPCODE_CALL_DIRECT);

    auto recursive_a = direct_leaf(1);
    auto recursive_b = direct_leaf(0);
    std::vector<CheckedFunctionTables> recursive;
    recursive.push_back(std::move(recursive_a));
    recursive.push_back(std::move(recursive_b));
    assert(fold_checked_region_inlines(recursive) == 0);

    auto asynchronous = constant_leaf();
    asynchronous.descriptor.asynchronous = true;
    auto async_caller = direct_leaf(1);
    std::vector<CheckedFunctionTables> async_program;
    async_program.push_back(std::move(async_caller));
    async_program.push_back(std::move(asynchronous));
    assert(fold_checked_region_inlines(async_program) == 0);

    auto exits = multiple_return();
    assert(normalize_checked_single_returns(std::span<CheckedFunctionTables>(&exits, 1)) == 1);
    std::size_t return_count = 0;
    for (const auto& block : exits.blocks)
        if (block.terminator.kind == VJ_CPP_TERMINATOR_RETURN) ++return_count;
    assert(return_count == 1 && exits.instructions.back().opcode == VJ_CPP_OPCODE_PHI);
    std::cout << "checked region inlining structural gates passed\n";
}
