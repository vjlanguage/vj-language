#include "vj/checked_region_inlining.hpp"
#include "vj/component_candidate_memory.hpp"
#include "support/require.hpp"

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
    function.parameters = {{0, VJ_CPP_SCALAR_BOOL, 0}};
    function.value_type_roots.assign(5, 1);

    auto load = instruction(VJ_CPP_OPCODE_LOAD_LOCAL, 1, VJ_CPP_SCALAR_BOOL);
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

static CheckedFunctionTables argument_caller(std::uint32_t target) {
    CheckedFunctionTables function;
    function.descriptor.value_count = 3;
    function.descriptor.entry_block = 0;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.value_type_roots.assign(3, 1);
    auto identity = instruction(VJ_CPP_OPCODE_FUNCTION_ID, 0, VJ_CPP_SCALAR_FUNCTION);
    identity.target_function = target; identity.immediate = target;
    auto argument = instruction(VJ_CPP_OPCODE_BOOL_CONSTANT, 1, VJ_CPP_SCALAR_BOOL);
    argument.immediate = 1;
    auto call = instruction(VJ_CPP_OPCODE_CALL_DIRECT, 2, VJ_CPP_SCALAR_INT);
    call.left = 0; call.target_function = target;
    call.first_call_argument = 0; call.call_argument_count = 1;
    function.instructions = {identity, argument, call};
    function.call_arguments = {{1}};
    function.blocks = {{0, 0, 3, {VJ_CPP_TERMINATOR_RETURN, 2, 0, 0, VJ_CPP_SCALAR_INT, 0}}};
    return function;
}

static void assert_return_types(const CheckedFunctionTables& function) {
    for (const auto& block : function.blocks) {
        if (block.terminator.kind == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH) {
            const auto condition = std::find_if(function.instructions.begin(), function.instructions.end(),
                [&](const auto& op) { return op.result == block.terminator.value; });
            VJ_TEST_REQUIRE(condition != function.instructions.end());
            VJ_TEST_REQUIRE(condition->result_type == VJ_CPP_SCALAR_BOOL);
        }
        if (block.terminator.kind != VJ_CPP_TERMINATOR_RETURN) continue;
        const auto producer = std::find_if(function.instructions.begin(), function.instructions.end(),
            [&](const auto& op) { return op.result == block.terminator.value; });
        VJ_TEST_REQUIRE(producer != function.instructions.end());
        VJ_TEST_REQUIRE(producer->result_type == function.descriptor.result_type);
    }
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

static CheckedFunctionTables forwarded_parameter() {
    CheckedFunctionTables function;
    function.descriptor.value_count = 1;
    function.descriptor.local_count = 1;
    function.descriptor.entry_block = 0;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.parameters = {{UINT32_MAX, VJ_CPP_SCALAR_INT, 0}};
    function.value_type_roots.assign(1, 1);
    auto load = instruction(VJ_CPP_OPCODE_LOAD_LOCAL, 0, VJ_CPP_SCALAR_INT);
    load.local_slot = 0;
    function.instructions = {load};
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
    ComponentCandidateMemory plan_denied(0);
    bool plan_exhausted = false;
    try { (void)checked_region_inline_plan(callee, {}, &plan_denied); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { plan_exhausted = true; }
    VJ_TEST_REQUIRE(plan_exhausted && plan_denied.reserved_bytes() == 0);
    ComponentCandidateMemory plan_allowed(65536);
    {
        const auto bounded_plan = checked_region_inline_plan(callee, {}, &plan_allowed);
        VJ_TEST_REQUIRE(bounded_plan && bounded_plan->blocks.size() == 4 && plan_allowed.reserved_bytes() > 0);
    }
    VJ_TEST_REQUIRE(plan_allowed.reserved_bytes() == 0);
    const auto plan = checked_region_inline_plan(callee);
    VJ_TEST_REQUIRE(plan && plan->blocks.size() == 4 && plan->return_block == 3);

    CheckedFunctionTables caller;
    caller.descriptor.value_count = 3;
    caller.descriptor.entry_block = 0;
    caller.descriptor.result_type = VJ_CPP_SCALAR_INT;
    caller.value_type_roots.assign(3, 1);
    auto identity = instruction(VJ_CPP_OPCODE_FUNCTION_ID, 0, VJ_CPP_SCALAR_FUNCTION);
    identity.target_function = 1;
    identity.immediate = 1;
    auto condition = instruction(VJ_CPP_OPCODE_BOOL_CONSTANT, 1, VJ_CPP_SCALAR_BOOL);
    condition.immediate = 1;
    auto call = instruction(VJ_CPP_OPCODE_CALL_DIRECT, 2, VJ_CPP_SCALAR_INT);
    call.left = 0;
    call.target_function = 1;
    call.call_argument_count = 1;
    caller.instructions = {identity, condition, call};
    caller.call_arguments = {{1}};
    caller.blocks = {{0, 0, 3, {VJ_CPP_TERMINATOR_RETURN, 2, 0, 0, VJ_CPP_SCALAR_INT, 0}}};

    // A call in a block that later suspends must not transfer the suspend's
    // result metadata to the newly created prefix branch.
    auto suspend_caller = caller;
    suspend_caller.descriptor.asynchronous = 1;
    suspend_caller.descriptor.value_count = 4;
    suspend_caller.value_type_roots.push_back(1);
    suspend_caller.instructions.push_back(instruction(VJ_CPP_OPCODE_CALL_HOST, 3, VJ_CPP_SCALAR_TASK));
    suspend_caller.blocks[0].instruction_count = 4;
    suspend_caller.blocks[0].terminator = {VJ_CPP_TERMINATOR_SUSPEND, 3, 1, 0, VJ_CPP_SCALAR_NULLABLE_HANDLE, 19};
    suspend_caller.blocks.push_back({1, 4, 0, {VJ_CPP_TERMINATOR_RETURN, 2, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    VJ_TEST_REQUIRE(checked_region_inline_call(suspend_caller, 2, callee, *plan));
    VJ_TEST_REQUIRE(suspend_caller.blocks.front().terminator.kind == VJ_CPP_TERMINATOR_BRANCH);
    VJ_TEST_REQUIRE(suspend_caller.blocks.front().terminator.result_type_index == 0);
    VJ_TEST_REQUIRE(std::any_of(suspend_caller.blocks.begin(), suspend_caller.blocks.end(), [](const auto& block) {
        return block.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND &&
            block.terminator.value == 3 && block.terminator.result_type_index == 19 &&
            block.terminator.first_block == 1;
    }));

    auto invalid_argument = caller;
    invalid_argument.call_arguments = {{99}};
    CheckedRegionInlineFailure failure = CheckedRegionInlineFailure::None;
    VJ_TEST_REQUIRE(!checked_region_inline_call(invalid_argument, 2, callee, *plan, &failure));
    VJ_TEST_REQUIRE(failure == CheckedRegionInlineFailure::Argument);

    auto bounded_caller = caller;
    ComponentCandidateMemory denied(0);
    bool exhausted = false;
    try { (void)checked_region_inline_call(bounded_caller, 2, callee, *plan, nullptr, &denied); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { exhausted = true; }
    VJ_TEST_REQUIRE(exhausted && denied.reserved_bytes() == 0);
    VJ_TEST_REQUIRE(bounded_caller.instructions.size() == 3 &&
           bounded_caller.instructions[2].opcode == VJ_CPP_OPCODE_CALL_DIRECT);
    ComponentCandidateMemory allowed(65536);
    VJ_TEST_REQUIRE(checked_region_inline_call(bounded_caller, 2, callee, *plan, nullptr, &allowed));
    VJ_TEST_REQUIRE(allowed.peak_reserved_bytes() > 0 && allowed.reserved_bytes() == 0);
    VJ_TEST_REQUIRE(bounded_caller.blocks.size() == 5);

    VJ_TEST_REQUIRE(checked_region_inline_call(caller, 2, callee, *plan));
    VJ_TEST_REQUIRE(caller.blocks.size() == 5);
    VJ_TEST_REQUIRE(caller.instructions.size() == 5);
    VJ_TEST_REQUIRE(caller.blocks.back().terminator.kind == VJ_CPP_TERMINATOR_RETURN);

    auto local_only_callee = callee;
    local_only_callee.parameters[0].value = UINT32_MAX;
    const auto local_only_plan = checked_region_inline_plan(local_only_callee);
    VJ_TEST_REQUIRE(local_only_plan);
    CheckedFunctionTables local_only_caller;
    local_only_caller.descriptor.value_count = 2;
    local_only_caller.descriptor.entry_block = 0;
    local_only_caller.descriptor.result_type = VJ_CPP_SCALAR_INT;
    local_only_caller.value_type_roots.assign(2, 1);
    auto local_only_argument = instruction(
        VJ_CPP_OPCODE_BOOL_CONSTANT, 0, VJ_CPP_SCALAR_BOOL);
    local_only_argument.immediate = 1;
    auto local_only_call = call;
    local_only_call.result = 1;
    local_only_call.left = UINT32_MAX;
    local_only_caller.instructions = {local_only_argument, local_only_call};
    local_only_caller.call_arguments = {{0}};
    local_only_caller.blocks = {{0, 0, 2,
        {VJ_CPP_TERMINATOR_RETURN, 1, 0, 0, VJ_CPP_SCALAR_INT, 0}}};
    VJ_TEST_REQUIRE(checked_region_inline_call(local_only_caller, 1, local_only_callee, *local_only_plan));
    for (const auto& op : local_only_caller.instructions)
        VJ_TEST_REQUIRE(op.opcode != VJ_CPP_OPCODE_CALL_DIRECT);

    CheckedFunctionTables phi_successor_caller;
    phi_successor_caller.descriptor.value_count = 4;
    phi_successor_caller.descriptor.entry_block = 0;
    phi_successor_caller.descriptor.result_type = VJ_CPP_SCALAR_INT;
    phi_successor_caller.value_type_roots.assign(4, 1);
    auto phi_identity = instruction(VJ_CPP_OPCODE_FUNCTION_ID, 0, VJ_CPP_SCALAR_FUNCTION);
    phi_identity.target_function = 1; phi_identity.immediate = 1;
    auto phi_condition = instruction(VJ_CPP_OPCODE_BOOL_CONSTANT, 1, VJ_CPP_SCALAR_BOOL);
    phi_condition.immediate = 1;
    auto phi_call = instruction(VJ_CPP_OPCODE_CALL_DIRECT, 2, VJ_CPP_SCALAR_INT);
    phi_call.left = 0; phi_call.target_function = 1;
    phi_call.first_call_argument = 0; phi_call.call_argument_count = 1;
    auto successor_phi = instruction(VJ_CPP_OPCODE_PHI, 3, VJ_CPP_SCALAR_INT);
    successor_phi.first_phi_input = 0; successor_phi.phi_input_count = 1;
    phi_successor_caller.instructions = {phi_identity, phi_condition, phi_call, successor_phi};
    phi_successor_caller.call_arguments = {{1}};
    phi_successor_caller.phi_inputs = {{0, 2}};
    phi_successor_caller.blocks = {
        {0, 0, 3, {VJ_CPP_TERMINATOR_BRANCH, 0, 1, 0, VJ_CPP_SCALAR_VOID, 0}},
        {1, 3, 1, {VJ_CPP_TERMINATOR_RETURN, 3, 0, 0, VJ_CPP_SCALAR_INT, 0}},
    };
    VJ_TEST_REQUIRE(checked_region_inline_call(phi_successor_caller, 2, callee, *plan));
    VJ_TEST_REQUIRE(phi_successor_caller.phi_inputs[0].predecessor != 0);
    const auto continuation_id = phi_successor_caller.phi_inputs[0].predecessor;
    VJ_TEST_REQUIRE(std::any_of(phi_successor_caller.blocks.begin(), phi_successor_caller.blocks.end(),
        [&](const auto& block) {
            return block.id == continuation_id && block.terminator.kind == VJ_CPP_TERMINATOR_BRANCH &&
                block.terminator.first_block == 1;
        }));

    auto forwarded = forwarded_parameter();
    const auto forwarded_plan = checked_region_inline_plan(forwarded);
    VJ_TEST_REQUIRE(forwarded_plan);
    auto forwarded_caller = argument_caller(1);
    const auto original_forwarded_instructions = forwarded_caller.instructions.size();
    failure = CheckedRegionInlineFailure::None;
    VJ_TEST_REQUIRE(!checked_region_inline_call(forwarded_caller, 2, forwarded, *forwarded_plan, &failure));
    VJ_TEST_REQUIRE(failure == CheckedRegionInlineFailure::Result);
    VJ_TEST_REQUIRE(forwarded_caller.instructions.size() == original_forwarded_instructions);
    VJ_TEST_REQUIRE(forwarded_caller.instructions[2].opcode == VJ_CPP_OPCODE_CALL_DIRECT);

    auto unauthenticated = caller;
    // The rewritten caller no longer contains the original callsite; construct
    // a minimal direct call without its dominating FunctionId.
    unauthenticated.instructions = {call};
    unauthenticated.call_arguments = {{1}};
    unauthenticated.blocks = {{0, 0, 1, {VJ_CPP_TERMINATOR_RETURN, 2, 0, 0, VJ_CPP_SCALAR_INT, 0}}};
    unauthenticated.descriptor.value_count = 3;
    unauthenticated.value_type_roots.assign(3, 1);
    std::vector<CheckedFunctionTables> unauthenticated_program;
    unauthenticated_program.push_back(std::move(unauthenticated));
    unauthenticated_program.push_back(callee);
    VJ_TEST_REQUIRE(fold_checked_region_inlines(unauthenticated_program) == 0);

    auto cyclic = callee;
    cyclic.blocks[1].terminator.first_block = 1;
    VJ_TEST_REQUIRE(!checked_region_inline_plan(cyclic));

    // A synchronous call graph is rewritten transitively. The wrapper calls
    // the leaf, and the top-level caller must not retain either direct edge.
    auto leaf = constant_leaf();
    auto wrapper = direct_leaf(2);
    auto top = direct_leaf(1);
    std::vector<CheckedFunctionTables> chain;
    chain.push_back(std::move(top));
    chain.push_back(std::move(wrapper));
    chain.push_back(std::move(leaf));
    ComponentCandidateMemory graph_budget(65536);
    std::vector<std::uint8_t> rewritten_callers(chain.size());
    VJ_TEST_REQUIRE(fold_checked_region_inlines(chain, nullptr, {}, {}, &graph_budget, rewritten_callers) >= 2);
    VJ_TEST_REQUIRE(rewritten_callers[0] && rewritten_callers[1] && !rewritten_callers[2]);
    VJ_TEST_REQUIRE(graph_budget.peak_reserved_bytes() > 0 && graph_budget.reserved_bytes() == 0);
    for (const auto& op : chain[0].instructions) VJ_TEST_REQUIRE(op.opcode != VJ_CPP_OPCODE_CALL_DIRECT);

    // A rewritten caller can be a later callee. Its region plan must be
    // refreshed before another function clones its new block topology.
    std::vector<CheckedFunctionTables> rewritten_callee_chain;
    rewritten_callee_chain.push_back(argument_caller(1));
    rewritten_callee_chain.push_back(branching_callee());
    rewritten_callee_chain.push_back(direct_leaf(0));
    VJ_TEST_REQUIRE(fold_checked_region_inlines(rewritten_callee_chain) >= 2);
    for (const auto& function : rewritten_callee_chain) assert_return_types(function);

    auto recursive_a = direct_leaf(1);
    auto recursive_b = direct_leaf(0);
    std::vector<CheckedFunctionTables> recursive;
    recursive.push_back(std::move(recursive_a));
    recursive.push_back(std::move(recursive_b));
    VJ_TEST_REQUIRE(fold_checked_region_inlines(recursive, nullptr, {}, {}, &graph_budget) == 0);
    VJ_TEST_REQUIRE(graph_budget.reserved_bytes() == 0);

    auto asynchronous = constant_leaf();
    asynchronous.descriptor.asynchronous = true;
    auto async_caller = direct_leaf(1);
    std::vector<CheckedFunctionTables> async_program;
    async_program.push_back(std::move(async_caller));
    async_program.push_back(std::move(asynchronous));
    VJ_TEST_REQUIRE(fold_checked_region_inlines(async_program) == 0);

    auto exits = multiple_return();
    VJ_TEST_REQUIRE(normalize_checked_single_returns(std::span<CheckedFunctionTables>(&exits, 1)) == 1);
    std::size_t return_count = 0;
    for (const auto& block : exits.blocks)
        if (block.terminator.kind == VJ_CPP_TERMINATOR_RETURN) ++return_count;
    VJ_TEST_REQUIRE(return_count == 1 && exits.instructions.back().opcode == VJ_CPP_OPCODE_PHI);
    std::cout << "checked region inlining structural gates passed\n";
}
