#pragma once

#include "vj/checked_source_owner.hpp"
#include "vj/checked_execution_instances.hpp"
#include "require.hpp"
#include <filesystem>
#include <iostream>

inline void checked_call_instances_ignore_ast_payloads() {
    using namespace vj::engine::cpp;
    const std::string text =
        "func echo<T>(value: T) -> T { return value; } "
        "func forward<U>(value: U) -> U { return echo<U>(value); } "
        "func recurse<T>(value: T, depth: int) -> T { "
        "if depth == 0 { return value; } return recurse<T>(value, depth - 1); } "
        "func phantom<T>() -> int { return 1; } "
        "func identity(value: int) -> int { return value; } "
        "let first: int = echo<int>(19); let word: string = echo<string>(\"checked\"); "
        "let reader: func() -> int = () => echo<int>(1); "
        "let second: int = echo<int>(0); "
        "struct Box<T> { value: T } "
        "impl<T> Box<T> { func choose<U>(value: U) -> U { return value; } } "
        "func main() -> int { let box: Box<int> = Box { value: first }; "
        "let run: func(int) -> int = identity; "
        "if box.choose(\"checked\") != word { return -1; } "
        "return forward<int>(first) + recurse<int>(20, 2) + phantom<int>() + phantom<string>() + reader() + run(0); }";
    for (const bool poison : {false, true}) {
        std::string error;
        auto owner = vj::semantic::CheckedSourceOwner::check(text,
            std::filesystem::absolute("tests/checkedCallInstances.vj").string(), error);
        if (!owner) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(owner);
        auto* analyzer = const_cast<SemanticAnalyzer*>(owner->graph().nodes()[0].analyzer);
        const auto* entry = symbol_table_lookup(analyzer->symbol_table, "main");
        VJ_TEST_REQUIRE(entry && entry->declaration);
        auto& summary = analyzer->checked_body_summaries.at(&entry->declaration->as.func);
        const auto sealed = CheckedTypedBody::seal(&entry->declaration->as.func,
            summary, summary.facts(), error);
        VJ_TEST_REQUIRE(sealed);
        unsigned own = 0, receivers = 0, calls = 0, globals = 0;
        const auto examine = [&](CheckedBodySummary& body, bool global) {
            for (auto& structure : body.expression_structures) {
                if (poison) {
                    auto* expression = const_cast<ASTExpr*>(structure.expression);
                    expression->inferred_type = nullptr;
                    if (structure.kind == ASTExprType::EXPR_IDENTIFIER)
                        expression->as.identifier.checked_binding = nullptr;
                    if (structure.kind == ASTExprType::EXPR_MEMBER)
                        expression->as.member.checked_binding = nullptr;
                    if (structure.kind == ASTExprType::EXPR_SCOPE_ACCESS)
                        expression->as.scope.checked_binding = nullptr;
                }
                if (structure.kind != ASTExprType::EXPR_CALL) continue;
                ++calls; globals += global;
                VJ_TEST_REQUIRE(structure.call_instantiation.valid());
                own += !structure.call_instantiation.own_arguments.empty();
                receivers += !structure.call_instantiation.receiver_arguments.empty();
                if (!poison) continue;
                auto* expression = const_cast<ASTExpr*>(structure.expression);
                VJ_TEST_REQUIRE(expression && expression->type == ASTExprType::EXPR_CALL);
                auto& call = expression->as.call;
                // Destroy the borrowed array contents as well as its pointer.
                // The checked publication must own its lists independently.
                for (std::size_t i = 0; i < call.checked_generic_argument_count; ++i)
                    const_cast<Type**>(call.checked_generic_arguments)[i] = nullptr;
                call.checked_generic_arguments = nullptr;
                call.checked_generic_argument_count = 0;
                call.checked_receiver_substitution = nullptr;
                call.checked_target = nullptr;
                call.checked_signature = nullptr;
                call.callee = nullptr;
            }
        };
        for (auto& [key, body] : analyzer->checked_body_summaries) examine(body, false);
        for (auto& [key, body] : analyzer->checked_global_summaries) examine(body, true);
        VJ_TEST_REQUIRE(calls >= 12 && own >= 11 && receivers >= 1 && globals == 4);
        auto lowered = CheckedSourceProgram::lower_admitted_graph(owner->graph(), *entry, error);
        if (!lowered) std::cerr << error << '\n';
        VJ_TEST_REQUIRE(lowered);
        const auto instances = lowered->lowering_context()->instances;
        unsigned phantom = 0, recurse = 0;
        for (const auto& function : instances->functions) {
            if (std::string_view(function->definition->name) == "phantom") ++phantom;
            if (std::string_view(function->definition->name) == "recurse") ++recurse;
        }
        VJ_TEST_REQUIRE(phantom == 2 && recurse == 1);
        const auto body = instances->typed_body_for(&entry->declaration->as.func, error);
        const auto* identity = symbol_table_lookup(analyzer->symbol_table, "identity");
        VJ_TEST_REQUIRE(body && identity);
        const auto& references = instances->functions[instances->entry]->types->references();
        const auto callable = std::find_if(references.begin(), references.end(),
            [&](const auto& value) { return value.second.declaration == identity->declaration; });
        VJ_TEST_REQUIRE(callable != references.end());
        const auto use = callable->first;
        const auto reference = callable->second;
        const auto foreign_body = std::make_shared<const CheckedTypedBody>(*body);
        CheckedInstanceTypeView valid;
        VJ_TEST_REQUIRE(valid.bind_body(body));
        VJ_TEST_REQUIRE(valid.publish_reference(*body, use, reference));
        VJ_TEST_REQUIRE(valid.publish_reference(*body, use, reference));
        VJ_TEST_REQUIRE(valid.reference(*body, use)->identity == reference.identity);
        CheckedInstanceTypeView recoverable;
        VJ_TEST_REQUIRE(recoverable.bind_body(body));
        VJ_TEST_REQUIRE(recoverable.publish_reference(*body, use, reference));
        VJ_TEST_REQUIRE(!recoverable.placed_snapshot([](std::uint32_t) -> std::optional<std::uint32_t> {
            return std::nullopt;
        }));
        VJ_TEST_REQUIRE(recoverable.publish_reference(*body, use, reference) && !recoverable.failed());
        VJ_TEST_REQUIRE(valid.expression_type(*body, use) == reference.signature);
        VJ_TEST_REQUIRE(!valid.reference(*foreign_body, use));
        VJ_TEST_REQUIRE(!valid.reference(*body, UINT32_MAX));
        const auto snapshot = valid.lowering_snapshot();
        const auto placed = valid.placed_snapshot([](std::uint32_t slot) { return std::optional(slot + 1); });
        VJ_TEST_REQUIRE(snapshot && snapshot->body() == body.get());
        VJ_TEST_REQUIRE(placed && placed->body() == body.get());
        VJ_TEST_REQUIRE(snapshot->reference(*body, use)->identity == reference.identity);
        VJ_TEST_REQUIRE(placed->reference(*body, use)->identity == reference.identity + 1);
        VJ_TEST_REQUIRE(valid.reference(*body, use)->identity == reference.identity);
        for (unsigned mutation = 0; mutation < 11; ++mutation) {
            CheckedInstanceTypeView rejected;
            if (mutation != 0) VJ_TEST_REQUIRE(rejected.bind_body(body));
            if ((mutation >= 3 && mutation <= 7) || mutation == 10)
                VJ_TEST_REQUIRE(rejected.publish_reference(*body, use, reference));
            auto candidate = reference;
            bool accepted = false;
            if (mutation == 0) accepted = rejected.publish_reference(*body, use, candidate);
            if (mutation == 1) accepted = rejected.publish_reference(*foreign_body, use, candidate);
            if (mutation == 2) accepted = rejected.publish_reference(*body, UINT32_MAX, candidate);
            if (mutation == 3) {
                candidate.declaration = entry->declaration;
                accepted = rejected.publish_reference(*body, use, candidate);
            }
            if (mutation == 4) {
                ++candidate.identity;
                accepted = rejected.publish_reference(*body, use, candidate);
            }
            if (mutation == 5) {
                candidate.signature = entry->type;
                accepted = rejected.publish_reference(*body, use, candidate);
            }
            if (mutation == 6) {
                VJ_TEST_REQUIRE(rejected.lowering_snapshot());
                accepted = rejected.publish_reference(*body, use, candidate);
            }
            if (mutation == 7) {
                const auto frozen = rejected.lowering_snapshot(); VJ_TEST_REQUIRE(frozen);
                accepted = frozen->publish_reference(*body, use, candidate);
                VJ_TEST_REQUIRE(frozen->failed() && !rejected.failed());
            }
            if (mutation == 8) accepted = rejected.bind_body(foreign_body);
            if (mutation == 9) {
                candidate.signature = nullptr;
                accepted = rejected.publish_reference(*body, use, candidate);
            }
            if (mutation == 10) {
                VJ_TEST_REQUIRE(rejected.placed_snapshot([](std::uint32_t slot) { return std::optional(slot); }));
                accepted = rejected.publish_reference(*body, use, candidate);
            }
            VJ_TEST_REQUIRE(!accepted && (mutation == 7 || rejected.failed()));
        }
        lowered->attach_source_generation(owner);
        auto source = std::move(*lowered).publish(error); VJ_TEST_REQUIRE(source);
        auto code = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(code);
        auto session = ComponentProductSession::create(code, 64, 65536, error); VJ_TEST_REQUIRE(session);
        const auto result = session->execute(error);
        VJ_TEST_REQUIRE(result && result->scalar(error)->bits == 42 && session->close(error));
        // Mutation of checked metadata, unlike mutation of syntax, is a hard
        // publication failure. Test both sealing and ordinary collection.
        auto malformed = summary;
        auto call = std::find_if(malformed.expression_structures.begin(), malformed.expression_structures.end(),
            [](const auto& value) { return value.kind == ASTExprType::EXPR_CALL &&
                !value.call_instantiation.own_arguments.empty(); });
        VJ_TEST_REQUIRE(call != malformed.expression_structures.end());
        const auto original = std::find_if(sealed->expression_structures.begin(), sealed->expression_structures.end(),
            [&](const auto& value) { return value.expression == call->expression; });
        VJ_TEST_REQUIRE(original != sealed->expression_structures.end());
        VJ_TEST_REQUIRE(original->call_instantiation.own_arguments[0]);
        for (unsigned mutation = 0; mutation < 5; ++mutation) {
            auto candidate = malformed;
            auto& value = candidate.expression_structures[call - malformed.expression_structures.begin()];
            if (mutation == 0) value.call_instantiation.published = false;
            if (mutation == 1) value.call_has_callee_operand = !value.call_has_callee_operand;
            if (mutation == 2) value.call_instantiation.own_arguments[0] = nullptr;
            if (mutation == 3) value.call_instantiation.receiver_arguments.push_back({nullptr, nullptr});
            if (mutation == 4) value.call_instantiation.callee = call->expression;
            VJ_TEST_REQUIRE(!CheckedTypedBody::seal(&entry->declaration->as.func, candidate, candidate.facts(), error));
            VJ_TEST_REQUIRE(error == "typed body seal found an incomplete checked call instantiation");
        }
        const auto receiver_position = std::find_if(summary.expression_structures.begin(), summary.expression_structures.end(),
            [](const auto& value) { return value.kind == ASTExprType::EXPR_CALL &&
                !value.call_instantiation.receiver_arguments.empty(); });
        VJ_TEST_REQUIRE(receiver_position != summary.expression_structures.end());
        const auto receiver_index = receiver_position - summary.expression_structures.begin();
        // Corrupt the checked call/callee relation while keeping its indexed
        // topology and callable signature valid. Calls publish first; later
        // value discovery must reject the different defining declaration.
        {
            auto saved_summary = summary;
            auto indexed_call = std::find_if(summary.expression_structures.begin(), summary.expression_structures.end(),
                [&](const auto& value) { return value.kind == ASTExprType::EXPR_CALL &&
                    value.call_target && !value.call_has_callee_operand &&
                    type_equal(value.call_signature, identity->type) &&
                    !value.call_instantiation.own_arguments.empty(); });
            auto callee = std::find_if(summary.expression_structures.begin(), summary.expression_structures.end(),
                [&](const auto& value) { return value.kind == ASTExprType::EXPR_IDENTIFIER && value.binding == identity; });
            VJ_TEST_REQUIRE(indexed_call != summary.expression_structures.end() &&
                callee != summary.expression_structures.end());
            indexed_call->call_has_callee_operand = true;
            indexed_call->call_instantiation.callee = callee->expression;
            indexed_call->operands.insert(indexed_call->operands.begin(), callee->expression);
            auto rejected = CheckedSourceProgram::lower_admitted_graph(owner->graph(), *entry, error);
            if (rejected) std::cerr << "conflicting indexed callable discovery was accepted\n";
            if (error != "execution instance indexed reference disagrees with its discovery target [function=main]")
                std::cerr << "conflicting indexed callable discovery diagnostic=" << error << '\n';
            VJ_TEST_REQUIRE(!rejected && error ==
                "execution instance indexed reference disagrees with its discovery target [function=main]");
            summary = std::move(saved_summary);
        }
        const auto* foreign = symbol_table_lookup(analyzer->symbol_table, "echo")->type->as.function.type_param_variables[0];
        for (unsigned mutation = 0; mutation < 3; ++mutation) {
            auto saved_summary = summary;
            auto& value = summary.expression_structures[receiver_index];
            if (mutation == 0) value.call_instantiation.receiver_arguments.push_back({foreign, foreign});
            if (mutation == 1) value.call_instantiation.receiver_arguments[0].parameter = foreign;
            if (mutation == 2) value.call_instantiation.callee = call->expression;
            auto rejected = CheckedSourceProgram::lower_admitted_graph(owner->graph(), *entry, error);
            VJ_TEST_REQUIRE(!rejected);
            std::cerr << "malformed receiver mutation=" << mutation << " diagnostic=" << error << '\n';
            VJ_TEST_REQUIRE(mutation == 2
                ? error.starts_with("typed body seal found an incomplete checked call instantiation")
                : error.find("receiver") != std::string::npos);
            summary = std::move(saved_summary);
        }
        const auto* first = symbol_table_lookup(analyzer->symbol_table, "first");
        const auto* second = symbol_table_lookup(analyzer->symbol_table, "second");
        VJ_TEST_REQUIRE(first && second && type_equal(first->type, second->type));
        auto& first_summary = analyzer->checked_global_summaries.at(first->declaration);
        const auto& second_summary = analyzer->checked_global_summaries.at(second->declaration);
        VJ_TEST_REQUIRE(!CheckedTypedBody::seal_initializer(first->declaration, second_summary, error));
        auto first_saved = first_summary;
        first_summary = second_summary;
        auto swapped = CheckedSourceProgram::lower_admitted_graph(owner->graph(), *entry, error);
        VJ_TEST_REQUIRE(!swapped && error.find("typed initializer seal requires") != std::string::npos);
        first_summary = std::move(first_saved);
        const auto saved = call->call_instantiation;
        call->call_instantiation.own_arguments.clear();
        auto saved_summary = summary;
        summary = malformed;
        auto rejected = CheckedSourceProgram::lower_admitted_graph(owner->graph(), *entry, error);
        VJ_TEST_REQUIRE(!rejected && error.find("execution instance call lacks ordered checked own arguments") != std::string::npos);
        summary = std::move(saved_summary);
        VJ_TEST_REQUIRE(saved.own_arguments[0] && original->call_instantiation.own_arguments[0]);
    }
    std::cout << "checked call instantiation: syntax-independent execution, global calls, forwarding, receiver, recursion, phantom identities and 10 malformed controls passed\n";
    std::cout << "checked instance sites: retained body/local indices, first-class callable syntax retirement, exact placement snapshots and 11 scope/freeze controls passed\n";
    std::cout << "checked instance targets: conflicting checked call/callee discovery rejects before execution passed\n";
}
