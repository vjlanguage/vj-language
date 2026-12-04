#include "vj/checked_source_program.hpp"
#include "doctest/doctest.h"
#include "isolated_doctest.hpp"
#include <cstdint>
#include <string>
#include <vector>

using namespace vj::engine::cpp;

TEST_CASE("reuses_unchanged_function_type_facts") {
    std::string error;
    std::vector<CheckedTypeNode> nodes(5);
    nodes[0].kind = IR_TYPE_I64;
    nodes[1].kind = IR_TYPE_I1;
    nodes[2].kind = IR_TYPE_F64;
    nodes[3].kind = IR_TYPE_VOID;
    nodes[4].kind = IR_TYPE_FUNCTION;
    nodes[4].children = {3};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {4, 0, 1, 2}, error);
    REQUIRE_UNARY(graph && error.empty());

    CheckedProgramTables tables;
    tables.checked_types_ = std::move(*graph);
    const auto word = [&](std::uint32_t node) {
        return *tables.checked_types_.identity(node);
    };
    tables.function_signatures_ = {word(4), word(4)};
    tables.function_results_ = {word(3), word(3)};
    tables.functions_.resize(2);

    std::vector<Function> functions(2);
    for (std::size_t index = 0; index < functions.size(); ++index) {
        auto& body = tables.functions_[index];
        body.descriptor.value_count = 1;
        body.descriptor.result_type = VJ_CPP_SCALAR_VOID;
        body.value_type_roots = {0};

        auto& function = functions[index];
        function.value_count = 1;
        function.result_type = ScalarType::Void;
        function.value_types = {index == 0 ? ScalarType::Bool : ScalarType::Int};
        function.blocks.resize(1);
        function.blocks[0].id = 0;
        function.blocks[0].terminator = {
            TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};

        Instruction operation{};
        operation.opcode = index == 0 ? Opcode::BoolConstant : Opcode::IntConstant;
        operation.result = 0;
        operation.result_type = function.value_types[0];
        function.blocks[0].instructions.push_back(operation);

        VjCppScalarCfgInstruction encoded{};
        encoded.opcode = static_cast<std::uint32_t>(operation.opcode);
        encoded.result = operation.result;
        encoded.result_type = static_cast<std::uint32_t>(operation.result_type);
        body.instructions.push_back(encoded);
    }

    auto layout = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error);
    REQUIRE_UNARY(layout && error.empty());
    auto prior = admit_cfg_type_transfers(tables, functions, *layout, error);
    REQUIRE_UNARY(prior && error.empty());
    REQUIRE_UNARY(prior->values[0][0] == word(1));
    REQUIRE_UNARY(prior->values[1][0] == word(0));
    const auto prior_functions = functions;

    functions[1].value_types[0] = ScalarType::Float;
    functions[1].blocks[0].instructions[0].opcode = Opcode::FloatConstant;
    functions[1].blocks[0].instructions[0].result_type = ScalarType::Float;
    tables.functions_[1].instructions[0].opcode =
        static_cast<std::uint32_t>(Opcode::FloatConstant);
    tables.functions_[1].instructions[0].result_type =
        static_cast<std::uint32_t>(ScalarType::Float);
    const std::uint8_t rewritten[]{0, 1};
    auto reused = admit_cfg_type_transfers(tables, functions, *layout, error,
        nullptr, nullptr, std::pmr::get_default_resource(), {}, &*prior, rewritten,
        std::span<const Function>{prior_functions});
    REQUIRE_UNARY(reused && error.empty());
    REQUIRE_UNARY(reused->reused_function_count == 1);
    REQUIRE_UNARY(reused->values[0][0] == prior->values[0][0]);
    REQUIRE_UNARY(reused->values[1][0] == word(2));

    auto recomputed = admit_cfg_type_transfers(tables, functions, *layout, error);
    REQUIRE_UNARY(recomputed && error.empty());
    REQUIRE_UNARY(reused->values == recomputed->values);
    REQUIRE_UNARY(reused->locals == recomputed->locals);
}

TEST_CASE("removed_capture_edge_invalidates_prior_component") {
    std::string error;
    std::vector<CheckedTypeNode> nodes(4);
    nodes[0].kind = IR_TYPE_I64;
    nodes[1].kind = IR_TYPE_I1;
    nodes[2].kind = IR_TYPE_VOID;
    nodes[3].kind = IR_TYPE_FUNCTION;
    nodes[3].children = {2};
    auto graph = CheckedTypeGraph::admit_owned(nodes, {3, 0, 1}, error);
    REQUIRE_UNARY(graph && error.empty());

    CheckedProgramTables tables;
    tables.checked_types_ = std::move(*graph);
    const auto word = [&](std::uint32_t node) {
        return *tables.checked_types_.identity(node);
    };
    tables.function_signatures_ = {word(3), word(3), word(3)};
    tables.function_results_ = {word(2), word(2), word(2)};
    tables.functions_.resize(3);
    tables.captures_.push_back({0, 0, VJ_CPP_SCALAR_INT, VJ_CPP_CAPTURE_VALUE});
    tables.capture_types_.push_back(word(0));

    std::vector<Function> functions(3);
    for (std::size_t index = 0; index < functions.size(); ++index) {
        auto& function = functions[index];
        function.value_count = 1;
        function.result_type = ScalarType::Void;
        function.value_types = {index == 0 ? ScalarType::Function :
            index == 1 ? ScalarType::Int : ScalarType::Bool};
        function.local_count = index < 2 ? 1 : 0;
        if (function.local_count) function.local_types = {ScalarType::Int};
        function.blocks.resize(1);
        function.blocks[0].id = 0;
        function.blocks[0].terminator = {
            TerminatorKind::Return, UINT32_MAX, 0, 0, ScalarType::Void};

        auto& body = tables.functions_[index];
        body.descriptor.value_count = 1;
        body.descriptor.local_count = function.local_count;
        body.descriptor.result_type = VJ_CPP_SCALAR_VOID;
        body.value_type_roots = {0};
        if (function.local_count) {
            body.local_type_roots = {word(0)};
        }
    }

    Instruction closure{};
    closure.opcode = Opcode::MakeClosure;
    closure.result = 0;
    closure.result_type = ScalarType::Function;
    closure.target_function = 1;
    closure.captures.push_back({0, 0, ScalarType::Int, CaptureMode::Value});
    functions[0].blocks[0].instructions.push_back(closure);
    VjCppScalarCfgInstruction encoded_closure{};
    encoded_closure.opcode = VJ_CPP_OPCODE_MAKE_CLOSURE;
    encoded_closure.result = 0;
    encoded_closure.result_type = VJ_CPP_SCALAR_FUNCTION;
    encoded_closure.target_function = 1;
    encoded_closure.reserved2 = 1;
    tables.functions_[0].instructions.push_back(encoded_closure);

    Instruction integer{};
    integer.opcode = Opcode::IntConstant;
    integer.result = 0;
    integer.result_type = ScalarType::Int;
    functions[1].blocks[0].instructions.push_back(integer);
    VjCppScalarCfgInstruction encoded_integer{};
    encoded_integer.opcode = VJ_CPP_OPCODE_INT_CONSTANT;
    encoded_integer.result = 0;
    encoded_integer.result_type = VJ_CPP_SCALAR_INT;
    tables.functions_[1].instructions.push_back(encoded_integer);

    Instruction boolean{};
    boolean.opcode = Opcode::BoolConstant;
    boolean.result = 0;
    boolean.result_type = ScalarType::Bool;
    functions[2].blocks[0].instructions.push_back(boolean);
    VjCppScalarCfgInstruction encoded_boolean{};
    encoded_boolean.opcode = VJ_CPP_OPCODE_BOOL_CONSTANT;
    encoded_boolean.result = 0;
    encoded_boolean.result_type = VJ_CPP_SCALAR_BOOL;
    tables.functions_[2].instructions.push_back(encoded_boolean);

    auto layout = CheckedAggregateLayoutPlan::capture(tables.checked_types_, error);
    REQUIRE_UNARY(layout && error.empty());
    auto prior = admit_cfg_type_transfers(tables, functions, *layout, error);
    REQUIRE_UNARY(prior && error.empty());
    const auto prior_functions = functions;

    const std::uint8_t unchanged[]{0, 0, 0};
    const auto fully_reused = admit_cfg_type_transfers(tables, functions, *layout, error,
        nullptr, nullptr, std::pmr::get_default_resource(), {}, &*prior, unchanged, prior_functions);
    REQUIRE_UNARY(fully_reused && fully_reused->reused_function_count == functions.size());
    REQUIRE_UNARY(fully_reused->values == prior->values && fully_reused->locals == prior->locals);
    REQUIRE_UNARY(fully_reused->unresolved == prior->unresolved);

    // A prior local row missing the exact captured identity cannot bypass
    // the active solver, even when no body is marked rewritten.
    prior->locals[1][0] = 0;
    const auto rebuilt_capture = admit_cfg_type_transfers(tables, functions, *layout, error,
        nullptr, nullptr, std::pmr::get_default_resource(), {}, &*prior, unchanged, prior_functions);
    REQUIRE_UNARY(rebuilt_capture && rebuilt_capture->reused_function_count == 1);
    REQUIRE_UNARY(rebuilt_capture->locals[0][0] == word(0) && rebuilt_capture->locals[1][0] == word(0));
    prior->locals[1][0] = word(0);

    // Removing the only current closure edge must still invalidate the old
    // connected component; the prior target function's proof depended on it.
    functions[0].blocks[0].instructions.clear();
    tables.functions_[0].instructions.clear();
    const std::uint8_t rewritten[]{1, 0, 0};
    auto reused = admit_cfg_type_transfers(tables, functions, *layout, error,
        nullptr, nullptr, std::pmr::get_default_resource(), {}, &*prior, rewritten,
        std::span<const Function>{prior_functions});
    REQUIRE_UNARY(reused && error.empty());
    REQUIRE_UNARY(reused->reused_function_count == 1);
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "GA");
}
