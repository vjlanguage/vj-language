#pragma once

#include "vj/checked_source_owner.hpp"
#include "require.hpp"
#include <filesystem>
#include <iostream>

inline void checked_callable_entries_ignore_declaration_payloads() {
    using namespace vj::engine::cpp;
    const std::string synchronous =
        "enum Choice { Empty, Number(int) } "
        "func makeValues() -> [int] { return [1, 2]; } "
        "func nullablePresent<T>(value: T?) -> bool { return value != null; } "
        "func withOptional<T>(value: T) -> bool { let optional: int? = 7; return nullablePresent<T>(value) && (optional ?? 0) == 7; } "
        "func selected(value: Choice) -> int { match value { Choice::Number(n) => { return n; } _ => { return 0; } } return 0; } "
        "func wrap<T>(value: T) -> T { let read: func() -> T = () => { return value; }; return read(); } "
        "func increment(value: int) -> int { let add: func(int) -> int = (delta: int) => value + delta; return add(1); } "
        "let globalSeed: int = 1; let globalRead: func() -> int = () => globalSeed; "
        "func main() -> int { let returnedValues: [int] = makeValues(); if returnedValues[0] != 1 { return -6; } "
        "let makeValuesIndirect: func() -> [int] = makeValues; if makeValuesIndirect()[1] != 2 { return -7; } "
        "if !withOptional<string>(\"yes\") { return -5; } if wrap<string>(\"yes\") != \"yes\" { return -1; } "
        "mut result: int = wrap<int>(20); result = result + increment(20); mut rangeSum: int = 0; for index in 0..2 { rangeSum = rangeSum + index; } "
        "if rangeSum != 1 { return -2; } mut arraySum: int = 0; for item in [1, 2] { arraySum = arraySum + item; } "
        "if arraySum != 3 { return -3; } if selected(Choice::Number(7)) != 7 { return -4; } return result + globalRead(); }";
    const std::string asynchronous =
        "async func increment(value: int) -> int { return value + 1; } "
        "async func main() -> int { return await increment(41); }";
    for (const auto& text : {synchronous, asynchronous}) {
      std::vector<std::vector<std::array<std::uint32_t, 3>>> original_call_locations;
      for (const bool poison : {false, true}) {
        std::string error;
        auto owner = vj::semantic::CheckedSourceOwner::check(text,
            std::filesystem::absolute("tests/checkedCallableEntry.vj").string(), error);
        if (!owner) std::cerr << error << '\n'; VJ_TEST_REQUIRE(owner);
        auto* analyzer = const_cast<SemanticAnalyzer*>(owner->graph().nodes()[0].analyzer);
        const auto* main = symbol_table_lookup(analyzer->symbol_table, "main");
        const auto* increment = symbol_table_lookup(analyzer->symbol_table, "increment");
        VJ_TEST_REQUIRE(main && increment);
        const auto* increment_owner = &increment->declaration->as.func;
        const auto& summary = analyzer->checked_body_summaries.at(increment_owner);
        VJ_TEST_REQUIRE(CheckedTypedBody::seal(increment_owner, summary, summary.facts(), error));
        for (unsigned mutation = 0; mutation < 7; ++mutation) {
            auto malformed = summary;
            if (mutation == 0) malformed.function_entry.published = false;
            if (mutation == 1) malformed.function_entry.owner = &main->declaration->as.func;
            if (mutation == 2) malformed.function_entry.root = nullptr;
            if (mutation == 3) {
                const auto child = std::find_if(summary.control_flow.begin(), summary.control_flow.end(),
                    [](const auto& fact) { return fact.parent != nullptr; });
                VJ_TEST_REQUIRE(child != summary.control_flow.end());
                malformed.function_entry.root = child->statement;
            }
            if (mutation == 4) malformed.function_entry.formals.clear();
            if (mutation == 5) malformed.function_entry.formals[0].binding = nullptr;
            if (mutation == 6)
                malformed.function_entry.formals[0].alias = malformed.function_entry.formals[0].binding;
            VJ_TEST_REQUIRE(!CheckedTypedBody::seal(increment_owner, malformed, malformed.facts(), error));
            VJ_TEST_REQUIRE(error.find("typed body seal") != std::string::npos);
        }
        if (text == synchronous) {
            const auto* optional = symbol_table_lookup(analyzer->symbol_table, "withOptional");
            VJ_TEST_REQUIRE(optional && optional->declaration);
            const auto& optional_summary = analyzer->checked_body_summaries.at(&optional->declaration->as.func);
            bool found_conversion = false;
            for (const auto& structure : optional_summary.expression_structures)
                for (const auto& conversion : structure.conversions) {
                    found_conversion = true;
                    VJ_TEST_REQUIRE(optional_summary.root_keys.contains(conversion.source_type));
                    VJ_TEST_REQUIRE(optional_summary.root_keys.contains(conversion.target_type));
                    VJ_TEST_REQUIRE(std::find(optional_summary.roots.begin(), optional_summary.roots.end(),
                        conversion.target_type) != optional_summary.roots.end());
                }
            VJ_TEST_REQUIRE(found_conversion);
        }
        ASTExpr foreign_expression{};
        ASTLambdaExpr foreign_lambda{};
        for (unsigned mutation = 0; mutation < 5; ++mutation) {
            auto malformed = summary;
            if (mutation == 0) malformed.callable_uses.push_back(nullptr);
            if (mutation == 1) malformed.callable_uses.push_back(&foreign_expression);
            if (mutation == 2) {
                const auto bound = std::find_if(summary.expression_structures.begin(), summary.expression_structures.end(),
                    [](const auto& value) { return value.binding != nullptr; });
                VJ_TEST_REQUIRE(bound != summary.expression_structures.end());
                malformed.callable_uses = {bound->expression, bound->expression};
            }
            if (mutation == 3) malformed.lambda_bodies.push_back(nullptr);
            if (mutation == 4) malformed.lambda_bodies.push_back(&foreign_lambda);
            VJ_TEST_REQUIRE(!CheckedTypedBody::seal(increment_owner, malformed, malformed.facts(), error));
            VJ_TEST_REQUIRE(error == (mutation < 3
                ? "typed body seal found an invalid callable discovery identity"
                : "typed body seal found an invalid lambda discovery identity"));
        }
        if (poison) {
            for (const auto& [identity, summary] : analyzer->checked_body_summaries) {
                auto& function = *const_cast<ASTFuncDecl*>(identity);
                for (std::size_t index = 0; index < function.checked_formal_count; ++index)
                    const_cast<ASTCheckedFormal*>(function.checked_formals)[index] = {};
                function.checked_formals = nullptr; function.checked_formal_count = 0;
                function.checked_formals_published = false; function.body = nullptr;
                function.is_async = !function.is_async; function.is_variadic = true; function.is_activity = true;
            }
            const auto poison_lambdas = [](CheckedBodySummary& body) {
                for (auto& structure : body.expression_structures) {
                    if (structure.kind != ASTExprType::EXPR_LAMBDA) continue;
                    auto& lambda = const_cast<ASTExpr*>(structure.expression)->as.lambda;
                    for (std::size_t index = 0; index < lambda.checked_formal_count; ++index)
                        const_cast<ASTCheckedFormal*>(lambda.checked_formals)[index] = {};
                    lambda.checked_formals = nullptr; lambda.checked_formal_count = 0;
                    lambda.checked_formals_published = false;
                    lambda.body_expr = nullptr; lambda.body_block = nullptr;
                    lambda.param_count = 0; lambda.capture_count = 0; lambda.captures = nullptr;
                    lambda.checked_scope = nullptr; lambda.inferred_type = nullptr;
                    lambda.is_expression = !lambda.is_expression;
                }
            };
            for (auto& [identity, body] : analyzer->checked_body_summaries) poison_lambdas(body);
            for (auto& [identity, body] : analyzer->checked_global_summaries) poison_lambdas(body);
        }
        auto lowered = CheckedSourceProgram::lower_admitted_graph(owner->graph(), *main, error);
        if (!lowered) std::cerr << error << '\n'; VJ_TEST_REQUIRE(lowered);
        const auto instances = lowered->lowering_context()->instances;
        VJ_TEST_REQUIRE(!instances->retained_typed_body_for(nullptr));
        for (const auto& function : instances->functions) {
            const auto* identity = &function->definition->declaration->as.func;
            const auto retained = instances->retained_typed_body_for(identity);
            VJ_TEST_REQUIRE(retained && instances->typed_body_for(identity, error) == retained);
        }
        const auto retained_body = instances->typed_body_for(increment_owner, error);
        VJ_TEST_REQUIRE(retained_body);
        CheckedBodyDiscovery before_discovery;
        CheckedInstanceTypeView discovery_types;
        VJ_TEST_REQUIRE(before_discovery.scan_body(*retained_body, error, discovery_types));
        std::unordered_set<std::uint32_t> checked_call_offsets;
        const auto retain_locations = [&](const CheckedTypedBody& body) {
            for (const auto& structure : body.expression_structures)
                if (structure.kind == ASTExprType::EXPR_CALL) {
                    VJ_TEST_REQUIRE(structure.source_offset <= UINT32_MAX);
                    checked_call_offsets.insert(static_cast<std::uint32_t>(structure.source_offset));
                }
        };
        const auto retire_payloads = [&](const CheckedTypedBody& body) {
            retain_locations(body);
            if (!poison) return;
            for (const auto& structure : body.expression_structures) {
                auto* expression = const_cast<ASTExpr*>(structure.expression);
                if (expression) {
                    *expression = {};
                    expression->type = ASTExprType::EXPR_NULL;
                    expression->location.offset = SIZE_MAX;
                }
            }
            for (const auto& structure : body.statement_structures) {
                auto* statement = const_cast<ASTStmt*>(structure.statement);
                if (statement) {
                    *statement = {}; statement->type = ASTStmtType::STMT_BREAK;
                    statement->location.offset = SIZE_MAX;
                }
            }
            auto& retired = const_cast<CheckedTypedBody&>(body);
            for (auto& expression : retired.expressions) expression.source = nullptr;
            for (auto& structure : retired.expression_structures) {
                structure.expression = nullptr;
                structure.lambda_identity = nullptr;
                structure.operands.clear();
                structure.checked_arguments.clear();
                structure.match_values.clear();
            }
            for (auto& structure : retired.statement_structures) {
                structure.primary_expression = nullptr; structure.secondary_expression = nullptr;
                structure.tertiary_expression = nullptr; structure.declaration_initializer = nullptr;
                structure.range_start = nullptr; structure.range_end = nullptr;
            }
            retired.expression_index.clear();
            retired.expression_order_index.clear();
            retired.function_entry.root = nullptr;
            for (auto& fact : retired.statements) { fact.source = nullptr; fact.parent = nullptr; }
            for (auto& structure : retired.statement_structures) {
                structure.statement = nullptr; structure.pattern = nullptr;
                structure.children.clear();
            }
            for (auto& pattern : retired.patterns) {
                pattern.source = nullptr; pattern.variant_inner = nullptr;
                pattern.variant_elements.clear(); pattern.variant_field_patterns.clear();
            }
            retired.statement_structure_index.clear(); retired.pattern_index.clear();
            retired.lambda_structure_index.clear();
            for (auto& lambda : retired.discovery_lambdas) lambda.identity = nullptr;
        };
        for (const auto& function : instances->functions) {
            const auto body = instances->typed_body_for(&function->definition->declaration->as.func, error);
            VJ_TEST_REQUIRE(body);
            retire_payloads(*body);
        }
        for (const auto& global : instances->global_initializers) {
            VJ_TEST_REQUIRE(global->body);
            retire_payloads(*global->body);
        }
        if (poison) {
            analyzer->checked_body_summaries.clear();
            analyzer->checked_global_summaries.clear();
        }
        if (poison && text == asynchronous) {
            for (unsigned mutation = 0; mutation < 3; ++mutation) {
                auto malformed = *retained_body;
                if (mutation == 0) {
                    auto literal = std::find_if(malformed.expression_structures.begin(), malformed.expression_structures.end(),
                        [](const auto& e) { return e.kind == ASTExprType::EXPR_INTEGER; });
                    VJ_TEST_REQUIRE(literal != malformed.expression_structures.end());
                    literal->has_literal_value = false;
                } else {
                    auto binary = std::find_if(malformed.expression_structures.begin(), malformed.expression_structures.end(),
                        [](const auto& e) { return e.kind == ASTExprType::EXPR_BINARY; });
                    VJ_TEST_REQUIRE(binary != malformed.expression_structures.end() && !binary->operand_expression_indices.empty());
                    const auto structure_id = static_cast<std::size_t>(binary - malformed.expression_structures.begin());
                    const auto use = std::find(malformed.expression_structure_indices.begin(), malformed.expression_structure_indices.end(), structure_id);
                    VJ_TEST_REQUIRE(use != malformed.expression_structure_indices.end());
                    binary->operand_expression_indices[0] = mutation == 1 ? UINT32_MAX :
                        static_cast<std::uint32_t>(use - malformed.expression_structure_indices.begin());
                }
                std::string rejected;
                VJ_TEST_REQUIRE(!CheckedExpressionCfg::lower_function(malformed, *increment->type, rejected));
                const std::string expected = mutation == 0 ? "indexed literal lacks" : mutation == 1 ? "operand index exceeds" : "graph contains a cycle";
                if (rejected.find(expected) == std::string::npos) std::cerr << rejected << '\n';
                VJ_TEST_REQUIRE(rejected.find(expected) != std::string::npos);
            }
            std::cout << "indexed expression rejection: missing literal, invalid operand and cycle reject without syntax provenance\n";
        }
        VJ_TEST_REQUIRE(instances->typed_body_for(increment_owner, error) == retained_body);
        CheckedBodyDiscovery after_discovery;
        VJ_TEST_REQUIRE(after_discovery.scan_body(*retained_body, error, discovery_types));
        VJ_TEST_REQUIRE(before_discovery.roots == after_discovery.roots);
        VJ_TEST_REQUIRE(before_discovery.bindings == after_discovery.bindings);
        VJ_TEST_REQUIRE(before_discovery.host_signatures == after_discovery.host_signatures);
        VJ_TEST_REQUIRE(before_discovery.lambda_bodies.size() == after_discovery.lambda_bodies.size());
        for (std::size_t index = 0; index < before_discovery.lambda_bodies.size(); ++index) {
            VJ_TEST_REQUIRE(before_discovery.lambda_bodies[index].body == after_discovery.lambda_bodies[index].body);
            VJ_TEST_REQUIRE(before_discovery.lambda_bodies[index].source_offset == after_discovery.lambda_bodies[index].source_offset);
        }
        lowered->attach_source_generation(owner);
        auto source = std::move(*lowered).publish(error); VJ_TEST_REQUIRE(source);
        auto code = CheckedComponentProgram::freeze(source, 4096, error);
        if (!code) std::cerr << error << '\n'; VJ_TEST_REQUIRE(code);
        if (text == asynchronous) {
            VJ_TEST_REQUIRE(!code->source()->host_signature({vj_http_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::HttpServe)}));
            VJ_TEST_REQUIRE(!code->source()->host_nominal_node(VJCompilerHostType::HttpRequest));
        }
        auto session = ComponentProductSession::create(code, 64, 65536, error); VJ_TEST_REQUIRE(session);
        const auto result = session->execute(error);
        if (!result) std::cerr << error << '\n';
        const auto scalar = result ? result->scalar(error) : std::nullopt;
        if (!scalar || scalar->bits != 42)
            std::cerr << "callable entry case=" << (text == asynchronous ? "async" : "sync")
                << " poison=" << poison << " result=" << (scalar ? std::to_string(scalar->bits) : "missing")
                << " error=" << error << '\n';
        VJ_TEST_REQUIRE(scalar && scalar->bits == 42);
        std::size_t indirect_calls = 0;
        std::vector<std::vector<std::array<std::uint32_t, 3>>> call_locations;
        for (const auto& function : code->source()->functions()) {
            auto& locations = call_locations.emplace_back();
            for (const auto& instruction : function.instructions) {
                if (instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT ||
                    instruction.opcode == VJ_CPP_OPCODE_CALL_HOST) {
                    // Include zero positions: generated direct dispatch has no
                    // call-site span, but losing a real span must not escape
                    // the exact original/retired-body comparison below.
                    locations.push_back({static_cast<std::uint32_t>(instruction.opcode),
                        instruction.source_start, instruction.source_end});
                    if (instruction.source_start)
                        VJ_TEST_REQUIRE(checked_call_offsets.contains(instruction.source_start));
                    VJ_TEST_REQUIRE(instruction.source_start == instruction.source_end);
                    if (instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) ++indirect_calls;
                }
            }
        }
        if (poison) VJ_TEST_REQUIRE(call_locations == original_call_locations);
        else original_call_locations = std::move(call_locations);
        if (text == synchronous) VJ_TEST_REQUIRE(indirect_calls >= 3);
        VJ_TEST_REQUIRE(session->close(error));
      }
    }
    {
        std::string error;
        auto owner = vj::semantic::CheckedSourceOwner::check(
            "func main() -> int { mut value: int = 1; value = 2; return value; }",
            std::filesystem::absolute("tests/indexedPlace.vj").string(), error);
        VJ_TEST_REQUIRE(owner);
        const auto* analyzer = owner->graph().nodes()[0].analyzer;
        const auto* main = symbol_table_lookup(analyzer->symbol_table, "main");
        VJ_TEST_REQUIRE(main && main->declaration);
        const auto* function = &main->declaration->as.func;
        const auto& summary = analyzer->checked_body_summaries.at(function);
        auto sealed = CheckedTypedBody::seal(function, summary, summary.facts(), error);
        VJ_TEST_REQUIRE(sealed);
        auto malformed = *sealed;
        for (auto& e : malformed.expressions) e.source = nullptr;
        for (auto& e : malformed.expression_structures) e.expression = nullptr;
        malformed.expression_index.clear(); malformed.expression_order_index.clear();
        const auto assignment = std::find_if(malformed.expression_structures.begin(), malformed.expression_structures.end(),
            [](const auto& e) { return e.kind == ASTExprType::EXPR_ASSIGNMENT; });
        VJ_TEST_REQUIRE(assignment != malformed.expression_structures.end() && !assignment->operand_expression_indices.empty());
        const auto target = assignment->operand_expression_indices[0];
        VJ_TEST_REQUIRE(target < malformed.expression_structure_indices.size());
        malformed.expression_structure_indices[target] = UINT32_MAX;
        VJ_TEST_REQUIRE(!CheckedExpressionCfg::lower_function(malformed, *main->type, error));
        if (error.find("assignment Place or storage type is not admitted") == std::string::npos) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(error.find("assignment Place or storage type is not admitted") != std::string::npos);
        std::cout << "indexed Place rejection: missing target structure rejects without syntax provenance\n";
    }
    {
        std::string error;
        auto owner = vj::semantic::CheckedSourceOwner::check(
            "func main() -> int { mut sum: int = 0; for index in 0..2 { sum = sum + index; } return sum; }",
            std::filesystem::absolute("tests/indexedLoopPattern.vj").string(), error);
        VJ_TEST_REQUIRE(owner);
        const auto* analyzer = owner->graph().nodes()[0].analyzer;
        const auto* main = symbol_table_lookup(analyzer->symbol_table, "main");
        VJ_TEST_REQUIRE(main && main->declaration);
        const auto* function = &main->declaration->as.func;
        const auto& summary = analyzer->checked_body_summaries.at(function);
        auto sealed = CheckedTypedBody::seal(function, summary, summary.facts(), error);
        VJ_TEST_REQUIRE(sealed);
        auto indexed = *sealed;
        for (auto& f : indexed.statements) { f.source = nullptr; f.parent = nullptr; }
        for (auto& f : indexed.statement_structures) { f.statement = nullptr; f.pattern = nullptr; f.children.clear(); }
        for (auto& f : indexed.patterns) f.source = nullptr;
        indexed.statement_structure_index.clear(); indexed.pattern_index.clear();
        VJ_TEST_REQUIRE(CheckedExpressionCfg::lower_function(indexed, *main->type, error));
        for (unsigned mutation = 0; mutation < 3; ++mutation) {
            auto bad = indexed;
            std::string expected;
            if (mutation < 2) {
                auto loop = std::find_if(bad.statement_structures.begin(), bad.statement_structures.end(),
                    [](const auto& f) { return f.kind == ASTStmtType::STMT_FOR_IN; });
                VJ_TEST_REQUIRE(loop != bad.statement_structures.end());
                loop->pattern_index = mutation == 0 ? UINT32_MAX : static_cast<std::uint32_t>(bad.patterns.size());
                expected = mutation == 0 ? "for-in statement topology" : "for-in statement lacks its sealed pattern";
            } else {
                const auto root = bad.function_entry.root_statement_index;
                VJ_TEST_REQUIRE(root < bad.statement_structure_indices.size());
                auto& block = bad.statement_structures[bad.statement_structure_indices[root]];
                VJ_TEST_REQUIRE(!block.child_statement_indices.empty());
                block.child_statement_indices.front() = static_cast<std::uint32_t>(bad.statements.size());
                expected = "block child index is invalid";
            }
            VJ_TEST_REQUIRE(!CheckedExpressionCfg::lower_function(bad, *main->type, error));
            if (error.find(expected) == std::string::npos) std::cerr << error << '\n';
            VJ_TEST_REQUIRE(error.find(expected) != std::string::npos);
        }
        std::cout << "indexed topology rejection: absent/invalid loop pattern and invalid statement child reject after syntax retirement\n";
    }
    std::cout << "checked callable preparation: pre-admission function/closure payload poisoning, captured-global holes and shared checked frames passed\n";
    std::cout << "indexed topology execution: range sum1, array sum3 and enum payload7 survive statement/pattern provenance retirement\n";
    std::cout << "checked CFG source independence: retired expression/statement payloads preserve assignment, indirect calls and checked locations passed\n";
    std::cout << "checked body discovery: immutable roots, bindings, hosts and closure locations survive source summary retirement and AST location poisoning passed\n";
    std::cout << "checked callable entries: sync/async, generic captures, expression/block/global closures, poisoned AST and 7 malformed controls passed\n";
}
