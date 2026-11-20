#include "vj/checked_forwarding_calls.hpp"
#include "support/require.hpp"
#include <cstdint>
#include <iostream>

using namespace vj::engine::cpp;

// Structural fixtures exercise the post-admission transformation. Product
// admission/execution tests independently establish typing and runtime safety.
static CheckedFunctionTables delegate(uint32_t target, bool host,
    std::vector<uint32_t> permutation = {0, 1}) {
    CheckedFunctionTables function;
    function.descriptor.value_count = 4;
    function.descriptor.local_count = 2;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.parameters = {{UINT32_MAX, VJ_CPP_SCALAR_INT, 0},
                           {UINT32_MAX, VJ_CPP_SCALAR_INT, 1}};
    VjCppScalarCfgInstruction load{};
    load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
    load.result_type = VJ_CPP_SCALAR_INT;
    load.result = 0;
    function.instructions.push_back(load);
    load.result = 1; load.local_slot = 1;
    function.instructions.push_back(load);
    VjCppScalarCfgInstruction identity{};
    identity.opcode = host ? VJ_CPP_OPCODE_HOST_FUNCTION_ID : VJ_CPP_OPCODE_FUNCTION_ID;
    identity.result = 2; identity.result_type = VJ_CPP_SCALAR_FUNCTION;
    identity.target_function = target; identity.immediate = target;
    function.instructions.push_back(identity);
    VjCppScalarCfgInstruction call{};
    call.opcode = host ? VJ_CPP_OPCODE_CALL_HOST : VJ_CPP_OPCODE_CALL_DIRECT;
    call.result = 3; call.result_type = VJ_CPP_SCALAR_INT;
    call.left = host ? 0 : 2; call.target_function = target;
    call.host_module_index = 7; call.host_function_ordinal = 11;
    call.host_result_type_index = 17;
    call.source_module_index = 19; call.source_start = 23; call.source_end = 29;
    call.call_argument_count = static_cast<uint32_t>(permutation.size());
    for (const auto value : permutation) function.call_arguments.push_back({value});
    function.instructions.push_back(call);
    function.blocks.push_back({0, 0, 4, {VJ_CPP_TERMINATOR_RETURN, 3, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    return function;
}

static CheckedFunctionTables non_forwarding_body() {
    CheckedFunctionTables function;
    function.descriptor.value_count = 5;
    function.descriptor.local_count = 2;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.parameters = {{UINT32_MAX, VJ_CPP_SCALAR_INT, 0},
                           {UINT32_MAX, VJ_CPP_SCALAR_INT, 1}};
    VjCppScalarCfgInstruction load{};
    load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
    load.result_type = VJ_CPP_SCALAR_INT;
    load.result = 0;
    function.instructions.push_back(load);
    load.result = 1; load.local_slot = 1;
    function.instructions.push_back(load);
    VjCppScalarCfgInstruction constant{};
    constant.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    constant.result_type = VJ_CPP_SCALAR_INT;
    constant.result = 2;
    constant.immediate = 1;
    function.instructions.push_back(constant);
    VjCppScalarCfgInstruction add{};
    add.opcode = VJ_CPP_OPCODE_ADD_INT;
    add.result_type = VJ_CPP_SCALAR_INT;
    add.result = 3;
    add.left = 0;
    add.right = 1;
    function.instructions.push_back(add);
    function.blocks.push_back({0, 0, 4, {VJ_CPP_TERMINATOR_RETURN, 3, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    return function;
}

int main() {
    {
        std::vector<CheckedFunctionTables> functions{delegate(1, false, {1, 0}),
                                                   delegate(2, false, {1, 0}), delegate(0, true)};
        std::vector<std::uint8_t> rewritten_callers(functions.size());
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions, {}, std::pmr::get_default_resource(), rewritten_callers) == 2);
        VJ_TEST_REQUIRE(rewritten_callers == std::vector<std::uint8_t>({1, 1, 0}));
        const auto& caller = functions[0];
        const auto& call = caller.instructions.back();
        VJ_TEST_REQUIRE(call.opcode == VJ_CPP_OPCODE_CALL_HOST && call.left == 0 && call.result == 3);
        VJ_TEST_REQUIRE(call.host_module_index == 7 && call.host_function_ordinal == 11);
        VJ_TEST_REQUIRE(call.host_result_type_index == 17 && call.source_start == 23 && call.source_end == 29);
        VJ_TEST_REQUIRE(caller.call_arguments[call.first_call_argument].value == 0);
        VJ_TEST_REQUIRE(caller.call_arguments[call.first_call_argument + 1].value == 1);
        VJ_TEST_REQUIRE(caller.instructions[2].target_function == 1); // First-class identity stays unchanged.
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0); // Idempotent artifact admission.
    }
    {
        std::vector<CheckedFunctionTables> functions{delegate(1, false, {1, 0}),
                                                   delegate(2, false, {1, 0}), delegate(0, true)};
        auto measured = std::make_shared<ComponentCandidateMemory>(1U << 20);
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions, {}, measured.get()) == 2);
        const auto peak = measured->peak_reserved_bytes();
        VJ_TEST_REQUIRE(peak > 0 && measured->reserved_bytes() == 0);
        std::cout << "forwarding_candidate_scratch_peak_bytes=" << peak << '\n';

        auto limited = std::make_shared<ComponentCandidateMemory>(peak - 1);
        auto retry = std::vector<CheckedFunctionTables>{delegate(1, false, {1, 0}),
                                                        delegate(2, false, {1, 0}), delegate(0, true)};
        bool rejected = false;
        try { (void)fold_checked_forwarding_calls(retry, {}, limited.get()); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { rejected = true; }
        VJ_TEST_REQUIRE(rejected && limited->reserved_bytes() == 0);
    }
    {
        std::vector<CheckedFunctionTables> functions{delegate(1, false), delegate(0, false)};
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0); // Recursive delegates cannot disappear.
    }
    {
        auto body = delegate(0, true, {1, 1});
        std::vector<CheckedFunctionTables> functions{delegate(1, false), body};
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 1);
        const auto& caller = functions[0]; const auto& call = caller.instructions.back();
        VJ_TEST_REQUIRE(caller.call_arguments[call.first_call_argument].value == 1);
        VJ_TEST_REQUIRE(caller.call_arguments[call.first_call_argument + 1].value == 1);
    }
    {
        auto body = delegate(0, true);
        body.parameters[0].scalar_type = VJ_CPP_SCALAR_HANDLE;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body)); // Aggregate entry copying is not elided.
        body = delegate(0, true);
        body.instructions[0].opcode = VJ_CPP_OPCODE_STORE_LOCAL;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body));
        body = delegate(0, true); body.instructions[0].local_slot = 2;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body)); // Capture/local mutation is not a parameter load.
        body = delegate(0, true); body.descriptor.asynchronous = 1;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body));
        body = delegate(0, true); body.blocks.push_back(body.blocks[0]);
        VJ_TEST_REQUIRE(!checked_forwarding_call(body));
    }
    {
        std::vector<CheckedFunctionTables> functions{delegate(1, false), delegate(0, true)};
        functions[0].instructions[2].target_function = 0;
        functions[0].instructions[2].immediate = 0;
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0); // No unproven dynamic target folding.
    }
    {
        // Without a terminal FunctionId SSA the rewrite is rejected rather
        // than manufacturing an unauthenticated direct-call operand.
        std::vector<CheckedFunctionTables> functions{delegate(1, false), non_forwarding_body(), delegate(0, false)};
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0);
        // Add an already-authenticated terminal identity to the caller. The
        // existing value is reused and no SSA renumbering is needed.
        auto& caller_body = functions[2];
        VjCppScalarCfgInstruction identity{};
        identity.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
        identity.result_type = VJ_CPP_SCALAR_FUNCTION;
        identity.result = 4;
        identity.target_function = 1;
        identity.immediate = 1;
        caller_body.instructions.insert(caller_body.instructions.begin() + 3, identity);
        caller_body.blocks.front().instruction_count = 5;
        caller_body.descriptor.value_count = 5;
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 1);
        const auto& call = caller_body.instructions.back();
        VJ_TEST_REQUIRE(call.opcode == VJ_CPP_OPCODE_CALL_DIRECT);
        VJ_TEST_REQUIRE(call.target_function == 1);
        VJ_TEST_REQUIRE(call.left == 4);
        VJ_TEST_REQUIRE(caller_body.call_arguments[call.first_call_argument].value == 0);
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0); // Artifact admission remains idempotent.
    }
    {
        auto asynchronous = non_forwarding_body();
        std::vector<CheckedFunctionTables> functions{delegate(1, false), asynchronous, delegate(0, false)};
        auto& caller_body = functions[2];
        VjCppScalarCfgInstruction identity{};
        identity.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
        identity.result_type = VJ_CPP_SCALAR_FUNCTION;
        identity.result = 4;
        identity.target_function = 1;
        identity.immediate = 1;
        caller_body.instructions.push_back(identity);
        caller_body.blocks.front().instruction_count = 5;
        caller_body.descriptor.value_count = 5;
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0); // A later definition does not dominate the call.
    }
    {
        auto asynchronous = non_forwarding_body();
        asynchronous.descriptor.asynchronous = 1;
        std::vector<CheckedFunctionTables> functions{delegate(1, false), asynchronous, delegate(0, false)};
        auto& caller_body = functions[2];
        VjCppScalarCfgInstruction identity{};
        identity.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
        identity.result_type = VJ_CPP_SCALAR_FUNCTION;
        identity.result = 4;
        identity.target_function = 1;
        identity.immediate = 1;
        caller_body.instructions.insert(caller_body.instructions.begin() + 3, identity);
        caller_body.blocks.front().instruction_count = 5;
        caller_body.descriptor.value_count = 5;
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0); // Async target keeps its spawn boundary.
    }
    {
        // Malformed call ranges are rejected before argument lookup.  An
        // admitted program cannot make the rewrite read beyond its call
        // argument table.
        auto caller = delegate(1, false);
        caller.instructions.back().call_argument_count = 3;
        std::vector<CheckedFunctionTables> functions{std::move(caller), delegate(0, true)};
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0);
    }
    {
        auto body = delegate(0, true);
        body.parameters[0].value = body.descriptor.value_count;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body));
        body = delegate(0, true);
        body.instructions[0].result = body.descriptor.value_count;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body));
        body = delegate(0, true);
        body.call_arguments[0].value = body.descriptor.value_count;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body));
        body = delegate(0, true);
        body.descriptor.value_count = 1u << 20;
        VJ_TEST_REQUIRE(!checked_forwarding_call(body));
    }
    {
        // A malformed SSA identity must not index the target table.  This is
        // intentionally checked here as well as in CFG admission because the
        // rewrite is a public artifact-admission boundary.
        auto caller = delegate(1, false);
        caller.instructions[2].result = caller.descriptor.value_count;
        std::vector<CheckedFunctionTables> functions{std::move(caller), delegate(0, true)};
        VJ_TEST_REQUIRE(fold_checked_forwarding_calls(functions) == 0);
    }
    std::cout << "checked forwarding call structural gates passed\n";
}
