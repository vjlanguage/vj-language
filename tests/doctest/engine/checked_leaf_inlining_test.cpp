#include "vj/checked_leaf_inlining.hpp"
#include "vj/component_candidate_memory.hpp"
#include "doctest/doctest.h"
#include <iostream>

using namespace vj::engine::cpp;

static CheckedFunctionTables leaf_add() {
    CheckedFunctionTables function;
    function.descriptor.value_count = 5;
    function.descriptor.local_count = 2;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.parameters = {{0, VJ_CPP_SCALAR_INT, 0}, {1, VJ_CPP_SCALAR_INT, 1}};
    VjCppScalarCfgInstruction load{};
    load.opcode = VJ_CPP_OPCODE_LOAD_LOCAL;
    load.result_type = VJ_CPP_SCALAR_INT;
    load.result = 2; load.local_slot = 0;
    function.instructions.push_back(load);
    load.result = 3; load.local_slot = 1;
    function.instructions.push_back(load);
    VjCppScalarCfgInstruction add{};
    add.opcode = VJ_CPP_OPCODE_ADD_INT;
    add.result_type = VJ_CPP_SCALAR_INT;
    add.result = 4; add.left = 2; add.right = 3;
    function.instructions.push_back(add);
    function.blocks.push_back({0, 0, 3, {VJ_CPP_TERMINATOR_RETURN, 4, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    function.value_type_roots.resize(5);
    return function;
}

static CheckedFunctionTables caller() {
    CheckedFunctionTables function;
    function.descriptor.value_count = 4;
    function.descriptor.local_count = 2;
    function.descriptor.result_type = VJ_CPP_SCALAR_INT;
    function.parameters = {{0, VJ_CPP_SCALAR_INT, 0}, {1, VJ_CPP_SCALAR_INT, 1}};
    VjCppScalarCfgInstruction identity{};
    identity.opcode = VJ_CPP_OPCODE_FUNCTION_ID;
    identity.result_type = VJ_CPP_SCALAR_FUNCTION;
    identity.result = 2; identity.target_function = 1; identity.immediate = 1;
    function.instructions.push_back(identity);
    VjCppScalarCfgInstruction call{};
    call.opcode = VJ_CPP_OPCODE_CALL_DIRECT;
    call.result_type = VJ_CPP_SCALAR_INT;
    call.result = 3; call.left = 2; call.target_function = 1;
    call.first_call_argument = 0; call.call_argument_count = 2;
    function.call_arguments = {{0}, {1}};
    function.instructions.push_back(call);
    function.blocks.push_back({0, 0, 2, {VJ_CPP_TERMINATOR_RETURN, 3, 0, 0, VJ_CPP_SCALAR_INT, 0}});
    function.value_type_roots.resize(4);
    return function;
}

static CheckedFunctionTables static_caller() {
    auto function = caller();
    function.instructions.erase(function.instructions.begin());
    function.descriptor.value_count = 3;
    function.instructions[0].result = 2;
    function.instructions[0].left = 0;
    function.instructions[0].target_function = 1;
    function.blocks[0].instruction_count = 1;
    function.blocks[0].terminator.value = 2;
    function.value_type_roots.resize(3);
    return function;
}

TEST_CASE("Checked leaf inlining respects memory limits and caller attribution") {
    {
        std::vector<CheckedFunctionTables> functions{caller(), leaf_add()};
        ComponentCandidateMemory denied(0);
        bool exhausted = false;
        try { (void)fold_checked_leaf_inlines(functions, nullptr, {}, &denied); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { exhausted = true; }
        REQUIRE_UNARY(exhausted && denied.reserved_bytes() == 0);
        REQUIRE_UNARY(functions[0].instructions.size() == 2 &&
               functions[0].instructions[1].opcode == VJ_CPP_OPCODE_CALL_DIRECT);
        ComponentCandidateMemory allowed(4096);
        REQUIRE_UNARY(fold_checked_leaf_inlines(functions, nullptr, {}, &allowed) == 1);
        REQUIRE_UNARY(allowed.peak_reserved_bytes() > 0 && allowed.reserved_bytes() == 0);
        REQUIRE_UNARY(functions[0].instructions[1].opcode == VJ_CPP_OPCODE_ADD_INT);
    }
    {
        std::vector<CheckedFunctionTables> functions{caller(), leaf_add()};
        std::vector<std::uint8_t> rewritten_callers(functions.size());
        REQUIRE_UNARY(fold_checked_leaf_inlines(functions, nullptr, {},
            std::pmr::get_default_resource(), rewritten_callers) == 1);
        REQUIRE_UNARY((rewritten_callers == std::vector<std::uint8_t>{1, 0}));
        REQUIRE_UNARY(functions[0].instructions.size() == 2);
        REQUIRE_UNARY(functions[0].instructions[1].opcode == VJ_CPP_OPCODE_ADD_INT);
        REQUIRE_UNARY(functions[0].instructions[1].result == 3);
        REQUIRE_UNARY(functions[0].instructions[1].left == 0);
        REQUIRE_UNARY(functions[0].instructions[1].right == 1);
        REQUIRE_UNARY(functions[0].blocks[0].instruction_count == 2);
        REQUIRE_UNARY(fold_checked_leaf_inlines(functions) == 0);
    }
    {
        auto body = leaf_add();
        body.instructions.back().opcode = VJ_CPP_OPCODE_STRING_CONSTANT;
        std::vector<CheckedFunctionTables> functions{caller(), body};
        REQUIRE_UNARY(!checked_leaf_inline_plan(functions[1]));
        REQUIRE_UNARY(fold_checked_leaf_inlines(functions) == 0);
    }
    {
        std::vector<CheckedFunctionTables> functions{static_caller(), leaf_add()};
        REQUIRE_UNARY(fold_checked_leaf_inlines(functions) == 1);
        REQUIRE_UNARY(functions[0].instructions.size() == 1);
        REQUIRE_UNARY(functions[0].instructions[0].opcode == VJ_CPP_OPCODE_ADD_INT);
        REQUIRE_UNARY(functions[0].instructions[0].left == 0);
        REQUIRE_UNARY(functions[0].instructions[0].right == 1);
    }
    std::cout << "checked leaf inlining structural gates passed\n";
}
