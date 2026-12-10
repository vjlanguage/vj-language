#pragma once

#include "vj/checked_source_owner.hpp"
#include "isolated_module_runner.hpp"
#include "require.hpp"
#include <filesystem>
#include <fstream>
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
                for (auto& arm : structure.match_arms) arm.value = nullptr;
            }
            for (auto& structure : retired.statement_structures) {
                structure.primary_expression = nullptr; structure.secondary_expression = nullptr;
                structure.tertiary_expression = nullptr; structure.declaration_initializer = nullptr;
                structure.range_start = nullptr; structure.range_end = nullptr;
            }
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

inline void checked_external_completion_await_lane_is_lowered() {
    using namespace vj::engine::cpp;
    const auto fixture_path = vj::test::module_source_path(
        "tests/fixtures/checkedExternalCompletionAwaitLane.vj");
    std::ifstream fixture(fixture_path, std::ios::binary);
    VJ_TEST_REQUIRE(fixture.good());
    const std::string source_text((std::istreambuf_iterator<char>(fixture)),
        std::istreambuf_iterator<char>());
    std::string error;
    auto owner = vj::semantic::CheckedSourceOwner::check(source_text,
        fixture_path.string(), error);
    if (!owner) std::cerr << error << '\n'; VJ_TEST_REQUIRE(owner);
    const auto* analyzer = owner->graph().nodes()[0].analyzer;
    for (const auto& node : owner->graph().nodes())
        std::cerr << "checked module owner: "
            << (node.analyzer && node.analyzer->source_path ? node.analyzer->source_path : "<none>")
            << '\n';
    const auto* main = symbol_table_lookup(analyzer->symbol_table, "main");
    VJ_TEST_REQUIRE(main && main->declaration);
    const auto* function = &main->declaration->as.func;
    const auto& summary = analyzer->checked_body_summaries.at(function);
    auto body = CheckedTypedBody::seal(function, summary, summary.facts(), error);
    if (!body) std::cerr << error << '\n'; VJ_TEST_REQUIRE(body);
    bool external_await = false;
    bool ordinary_await = false;
    for (std::size_t index = 0; index < body->expressions.size(); ++index) {
        const auto& expression = body->expressions[index];
        if (expression.kind != ASTExprType::EXPR_UNARY ||
            index >= body->expression_structure_indices.size()) continue;
        const auto structure_index = body->expression_structure_indices[index];
        if (structure_index >= body->expression_structures.size()) continue;
        const auto& structure = body->expression_structures[structure_index];
        if (structure.operation != ASTTokenKind::KW_AWAIT ||
            structure.operand_expression_indices.size() != 1) continue;
        const auto operand_index = structure.operand_expression_indices.front();
        if (operand_index >= body->expressions.size() ||
            body->expressions[operand_index].kind != ASTExprType::EXPR_CALL ||
            operand_index >= body->expression_structure_indices.size()) continue;
        const auto call_structure_index = body->expression_structure_indices[operand_index];
        if (call_structure_index >= body->expression_structures.size()) continue;
        const auto& call_structure = body->expression_structures[call_structure_index];
        const auto* target = body->expressions[operand_index].call_target;
        if (!target) target = call_structure.call_target;
        const auto* declaration_owner = target && target->declaration
            ? owner->graph().declaration_owner(target->declaration) : nullptr;
        const std::string_view declaration_owner_path = declaration_owner && declaration_owner->source_path
            ? std::string_view(declaration_owner->source_path) : std::string_view{};
        std::cerr << "await call target: ";
        if (!target) {
            std::cerr << "<none>";
        } else {
            std::cerr << static_cast<unsigned>(target->kind) << ' '
                << (target->name ? target->name : "<unnamed>") << " @ "
                << (target->module_path ? target->module_path : "<no-module-path>");
            const auto* linked_owner = target->definition_owner &&
                target->definition_owner->resolved_path
                ? target->definition_owner->resolved_path : nullptr;
            std::cerr << " | definition owner="
                << (linked_owner ? linked_owner : "<none>")
                << " | declaration owner="
                << (declaration_owner && declaration_owner->source_path
                    ? declaration_owner->source_path : "<none>");
        }
        std::cerr << '\n';
        const bool event_loop_owner = declaration_owner_path.ends_with("/std/eventLoop.vj") ||
            declaration_owner_path.ends_with("\\std\\eventLoop.vj");
        if (target && target->name && target->declaration &&
            target->declaration->type == ASTDeclType::DECL_FUNCTION &&
            target->declaration->as.func.name &&
            std::string_view(target->name) == "externalCompletion" &&
            std::string_view(target->declaration->as.func.name,
                target->declaration->as.func.name_length) == "externalCompletion" &&
            event_loop_owner) {
            external_await = true;
            std::cout << "externalCompletion await target: " << target->name << " @ "
                << declaration_owner_path << '\n';
        } else {
            ordinary_await = true;
        }
    }
    VJ_TEST_REQUIRE(external_await);
    VJ_TEST_REQUIRE(ordinary_await);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(owner->graph(), *main, error);
    if (!lowered) std::cerr << error << '\n'; VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(owner);
    auto source_program = std::move(*lowered).publish(error);
    if (!source_program) std::cerr << error << '\n'; VJ_TEST_REQUIRE(source_program);
    auto component = CheckedComponentProgram::freeze(source_program, 4096, error);
    if (!component) std::cerr << error << '\n'; VJ_TEST_REQUIRE(component);
    const auto names = component->source()->function_names();
    std::vector<std::uint32_t> suspend_lanes;
    for (std::size_t index = 0; index < names.size(); ++index) {
        if (std::string_view(names[index].data(), names[index].size()) != "main") continue;
        const auto plan = component->function_plan(static_cast<std::uint32_t>(index), error);
        if (!plan) std::cerr << error << '\n'; VJ_TEST_REQUIRE(plan);
        VJ_TEST_REQUIRE(plan->body_owner);
        for (const auto& block : plan->body_owner->blocks)
            if (block.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND)
                suspend_lanes.push_back(block.terminator.second_block);
    }
    std::sort(suspend_lanes.begin(), suspend_lanes.end());
    const std::vector<std::uint32_t> expected_lanes{0, 1};
    if (suspend_lanes != expected_lanes) {
        std::cerr << "main Suspend lanes:";
        for (const auto lane : suspend_lanes) std::cerr << ' ' << lane;
        std::cerr << " | checked functions:";
        for (const auto& name : names) std::cerr << ' ' << name;
        std::cerr << '\n';
    }
    VJ_TEST_REQUIRE(suspend_lanes == expected_lanes);
    std::cout << "materialized main Suspend lanes:";
    for (const auto lane : suspend_lanes) std::cout << ' ' << lane;
    std::cout << '\n';
}

inline void checked_backendboot_render_callback_await_lanes() {
    using namespace vj::engine::cpp;
    const auto fixture_path = vj::test::module_source_path(
        "vj_packages/backendBoot/tests/renderCallbackGraph.vj");
    std::ifstream fixture(fixture_path, std::ios::binary);
    VJ_TEST_REQUIRE(fixture.good());
    const std::string source_text((std::istreambuf_iterator<char>(fixture)),
        std::istreambuf_iterator<char>());
    std::string error;
    auto owner = vj::semantic::CheckedSourceOwner::check(source_text,
        fixture_path.string(), error, {}, vj::test::module_source_path(".").lexically_normal().string());
    if (!owner) std::cerr << error << '\n'; VJ_TEST_REQUIRE(owner);

    const SemanticAnalyzer* entry_analyzer = nullptr;
    const SemanticAnalyzer* views_analyzer = nullptr;
    for (const auto& node : owner->graph().nodes()) {
        if (!node.analyzer || !node.analyzer->source_path) continue;
        const std::string_view path(node.analyzer->source_path);
        if (path == fixture_path.string()) entry_analyzer = node.analyzer;
        if (path.ends_with("/vj_packages/backendBoot/src/views.vj") ||
            path.ends_with("\\vj_packages\\backendBoot\\src\\views.vj"))
            views_analyzer = node.analyzer;
    }
    VJ_TEST_REQUIRE(entry_analyzer && views_analyzer);
    const auto* main = symbol_table_lookup(entry_analyzer->symbol_table, "main");
    const auto* render_callback = symbol_table_lookup(views_analyzer->symbol_table,
        "renderWithCallback");
    const auto* render_internal = symbol_table_lookup(views_analyzer->symbol_table, "renderInternal");
    const auto* render_callback_async = symbol_table_lookup(
        views_analyzer->symbol_table, "renderWithCallbackAsync");
    VJ_TEST_REQUIRE(main && render_callback && render_internal && render_callback_async);

    const auto check_external_target = [&](const Symbol* function, std::size_t expected_count) {
        VJ_TEST_REQUIRE(function && function->declaration &&
            function->declaration->type == ASTDeclType::DECL_FUNCTION);
        const auto& summary = views_analyzer->checked_body_summaries.at(
            &function->declaration->as.func);
        auto body = CheckedTypedBody::seal(&function->declaration->as.func,
            summary, summary.facts(), error);
        if (!body) std::cerr << error << '\n'; VJ_TEST_REQUIRE(body);
        std::size_t observed = 0;
        for (std::size_t index = 0; index < body->expressions.size(); ++index) {
            if (body->expressions[index].kind != ASTExprType::EXPR_UNARY ||
                index >= body->expression_structure_indices.size()) continue;
            const auto structure_index = body->expression_structure_indices[index];
            if (structure_index >= body->expression_structures.size()) continue;
            const auto& unary = body->expression_structures[structure_index];
            if (unary.operation != ASTTokenKind::KW_AWAIT ||
                unary.operand_expression_indices.size() != 1) continue;
            const auto operand = unary.operand_expression_indices.front();
            if (operand >= body->expressions.size() ||
                body->expressions[operand].kind != ASTExprType::EXPR_CALL ||
                operand >= body->expression_structure_indices.size()) continue;
            const auto call_index = body->expression_structure_indices[operand];
            if (call_index >= body->expression_structures.size()) continue;
            const auto& call = body->expression_structures[call_index];
            const auto* target = body->expressions[operand].call_target
                ? body->expressions[operand].call_target : call.call_target;
            if (!target || !target->name ||
                std::string_view(target->name) != "externalCompletion") continue;
            const auto* declaration_owner = target->declaration
                ? owner->graph().declaration_owner(target->declaration) : nullptr;
            const std::string_view module_path = target->module_path
                ? std::string_view(target->module_path) : std::string_view{};
            const std::string_view owner_path = declaration_owner && declaration_owner->source_path
                ? std::string_view(declaration_owner->source_path) : std::string_view{};
            std::cerr << "backendBoot await target: " << target->name
                << " @ " << (target->module_path ? target->module_path : "<no-module-path>")
                << " | owner=" << (declaration_owner && declaration_owner->source_path
                    ? declaration_owner->source_path : "<none>") << '\n';
            const bool canonical_module = module_path == "std.eventLoop" ||
                module_path.ends_with("/std/eventLoop.vj") ||
                module_path.ends_with("\\std\\eventLoop.vj");
            const bool canonical_owner = owner_path.ends_with("/std/eventLoop.vj") ||
                owner_path.ends_with("\\std\\eventLoop.vj");
            VJ_TEST_REQUIRE(canonical_module || canonical_owner);
            ++observed;
        }
        VJ_TEST_REQUIRE(observed == expected_count);
        return observed;
    };
    check_external_target(render_internal, 2);
    check_external_target(render_callback_async, 1);

    auto lowered = CheckedSourceProgram::lower_admitted_graph(
        owner->graph(), *render_callback, error);
    if (!lowered) std::cerr << error << '\n'; VJ_TEST_REQUIRE(lowered);
    lowered->attach_source_generation(owner);
    auto source_program = std::move(*lowered).publish(error);
    if (!source_program) std::cerr << error << '\n'; VJ_TEST_REQUIRE(source_program);
    auto component = CheckedComponentProgram::freeze(source_program, 4096, error);
    if (!component) std::cerr << error << '\n'; VJ_TEST_REQUIRE(component);

    const auto names = component->source()->function_names();
    const auto require_lanes = [&](std::string_view suffix,
                                  std::vector<std::uint32_t> expected) {
        std::vector<std::uint32_t> lanes;
        bool found = false;
        for (std::size_t index = 0; index < names.size(); ++index) {
            const std::string_view name(names[index].data(), names[index].size());
            if (!name.ends_with(suffix)) continue;
            found = true;
            const auto plan = component->function_plan(static_cast<std::uint32_t>(index), error);
            if (!plan) std::cerr << error << '\n'; VJ_TEST_REQUIRE(plan);
            VJ_TEST_REQUIRE(plan->body_owner);
            for (const auto& block : plan->body_owner->blocks)
                if (block.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND)
                    lanes.push_back(block.terminator.second_block);
        }
        std::sort(lanes.begin(), lanes.end());
        std::sort(expected.begin(), expected.end());
        std::cout << suffix << " Suspend lanes:";
        for (const auto lane : lanes) std::cout << ' ' << lane;
        std::cout << '\n';
        VJ_TEST_REQUIRE(found);
        VJ_TEST_REQUIRE(lanes == expected);
    };
    require_lanes("renderWithCallbackAsync", {1});
    require_lanes("renderInternal", {0, 0, 1, 1});
}
