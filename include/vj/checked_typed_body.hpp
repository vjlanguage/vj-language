#pragma once

#include "vj/checked_body_fact.hpp"
#include <memory>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>
#include <unordered_map>

// Immutable semantic body product. Source pointers are retained only as
// provenance during the C++ migration; consumers must use the copied checked
// fields and the sealed structural indexes instead of re-running semantic
// discovery.
struct CheckedTypedBody final {
    struct Expression final {
        const ASTExpr* source = nullptr;
        ASTExprType kind = ASTExprType::EXPR_INTEGER;
        const Type* type = nullptr;
        const Symbol* binding = nullptr;
        const Symbol* call_target = nullptr;
        const Type* call_signature = nullptr;
    };
    struct Statement final {
        const ASTStmt* source = nullptr;
        const ASTStmt* parent = nullptr;
        ASTStmtType kind = ASTStmtType::STMT_EMPTY;
        std::uint32_t ordinal = 0;
    };
    struct Pattern final {
        const ASTPattern* source = nullptr;
        ASTPatternKind kind = ASTPatternKind::PATTERN_WILDCARD;
        const Type* type = nullptr;
        const Symbol* binding = nullptr;
        // Variant identity and payload topology are copied at seal time. The
        // source pointer is provenance only; typed lowering must not reread
        // ASTPattern's mutable union.
        const Symbol* variant = nullptr;
        bool variant_is_type_pattern = false;
        const ASTPattern* variant_inner = nullptr;
        std::uint32_t variant_inner_index = UINT32_MAX;
        ASTPatternKind variant_inner_kind = ASTPatternKind::PATTERN_WILDCARD;
        bool variant_inner_has_rest = false;
        std::vector<const ASTPattern*> variant_elements;
        std::vector<std::uint32_t> variant_element_indices;
        std::vector<const ASTPattern*> variant_field_patterns;
        std::vector<std::uint32_t> variant_field_pattern_indices;
        std::vector<std::string> variant_field_names;
    };

    const ASTFuncDecl* owner = nullptr;
    std::vector<Expression> expressions;
    std::unordered_map<const ASTExpr*, std::size_t> expression_index;
    // Stable semantic order, retained separately from the fact storage order
    // because facts may include declarations and patterns.
    std::vector<const ASTExpr*> expression_order;
    std::unordered_map<const ASTExpr*, std::size_t> expression_order_index;
    std::vector<CheckedExpressionStructure> expression_structures;
    std::unordered_map<const ASTExpr*, std::size_t> expression_structure_index;
    // Direct expression-id to structure identity.  Sealed lowering must not
    // rediscover this relation through source-pointer hash lookups.
    std::vector<std::uint32_t> expression_structure_indices;
    std::unordered_map<const ASTLambdaExpr*, std::size_t> lambda_structure_index;
    std::vector<Statement> statements;
    std::vector<CheckedStatementStructure> statement_structures;
    std::unordered_map<const ASTStmt*, std::size_t> statement_structure_index;
    // Direct checked statement identity used by recursive lowering.
    std::vector<std::uint32_t> statement_structure_indices;
    std::vector<Pattern> patterns;
    std::unordered_map<const ASTPattern*, std::size_t> pattern_index;

    static std::shared_ptr<const CheckedTypedBody> seal(
        const ASTFuncDecl* owner,
        const CheckedBodySummary& summary,
        std::span<const CheckedBodyFact> facts,
        std::string& error) {
        error.clear();
        if (!owner || summary.statements.size() != summary.control_flow.size() ||
            summary.statement_keys.size() != summary.statements.size()) {
            error = "typed body seal requires a complete checked statement index";
            return {};
        }
        std::unordered_set<const ASTStmt*> statement_set;
        statement_set.reserve(summary.statements.size());
        for (std::size_t index = 0; index < summary.statements.size(); ++index) {
            const auto* statement = summary.statements[index];
            if (!statement || !statement_set.insert(statement).second ||
                !summary.statement_keys.contains(statement)) {
                error = "typed body seal requires a unique checked statement index";
                return {};
            }
            if (summary.control_flow[index].statement != statement ||
                summary.control_flow[index].kind != statement->type) {
                error = "typed body seal found a statement/control-flow mismatch";
                return {};
            }
        }
        for (const auto* statement : summary.statement_keys) {
            if (!statement_set.contains(statement)) {
                error = "typed body seal found a statement key outside the checked statement index";
                return {};
            }
        }
        auto result = std::make_shared<CheckedTypedBody>();
        result->owner = owner;
        result->expression_order.reserve(summary.expression_order.size());
        std::unordered_set<const ASTExpr*> expression_set;
        expression_set.reserve(summary.expression_order.size());
        for (const auto* expression : summary.expression_order) {
            if (!expression || !expression_set.insert(expression).second ||
                !summary.expression_order_keys.contains(expression)) {
                error = "typed body seal requires a unique checked expression order";
                return {};
            }
            result->expression_order_index.emplace(expression, result->expression_order.size());
            result->expression_order.push_back(expression);
        }
        for (const auto* expression : summary.expression_order_keys) {
            if (!expression_set.contains(expression)) {
                error = "typed body seal found an expression order key outside the checked expression order";
                return {};
            }
        }
        if (summary.expression_structure_keys.size() != summary.expression_structures.size()) {
            error = "typed body seal requires a complete expression structure index";
            return {};
        }
        result->expression_structures = summary.expression_structures;
        std::unordered_set<const ASTExpr*> expression_structure_set;
        expression_structure_set.reserve(result->expression_structures.size());
        for (std::size_t index = 0; index < result->expression_structures.size(); ++index) {
            const auto* expression = result->expression_structures[index].expression;
            if (!expression || !result->expression_order_index.contains(expression)) {
                error = "typed body seal found an expression structure outside expression order";
                return {};
            }
            if (!expression_structure_set.insert(expression).second) {
                error = "typed body seal found a duplicate expression structure owner";
                return {};
            }
            result->expression_structure_index.emplace(expression, index);
        }
        for (const auto* expression : summary.expression_structure_keys) {
            if (!expression_structure_set.contains(expression)) {
                error = "typed body seal found an expression structure key outside the sealed structures";
                return {};
            }
        }
        result->statements.reserve(summary.control_flow.size());
        for (const auto& fact : summary.control_flow)
            result->statements.push_back({fact.statement, fact.parent, fact.kind, fact.ordinal});
        std::unordered_map<const ASTStmt*, std::uint32_t> statement_ids;
        for (std::size_t index = 0; index < result->statements.size(); ++index) {
            if (index > UINT32_MAX || !result->statements[index].source) continue;
            statement_ids.emplace(result->statements[index].source, static_cast<std::uint32_t>(index));
        }
        result->statement_structures = summary.statement_structures;
        std::unordered_set<const ASTStmt*> statement_structure_set;
        statement_structure_set.reserve(result->statement_structures.size());
        for (std::size_t index = 0; index < result->statement_structures.size(); ++index) {
            const auto* statement = result->statement_structures[index].statement;
            if (!statement || !statement_set.contains(statement)) {
                error = "typed body seal found a statement structure outside the checked statement product";
                return {};
            }
            if (!statement_structure_set.insert(statement).second) {
                error = "typed body seal found a duplicate statement structure owner";
                return {};
            }
            result->statement_structure_index.emplace(statement, index);
            auto& structure = result->statement_structures[index];
            structure.child_statement_indices.clear();
            structure.child_statement_indices.reserve(structure.children.size());
            for (const auto* child : structure.children) {
                const auto found = statement_ids.find(child);
                if (found == statement_ids.end()) {
                    error = "typed body seal found a statement child outside the checked statement product";
                    return {};
                }
                structure.child_statement_indices.push_back(found->second);
            }
        }
        if (summary.statement_structure_keys.size() != summary.statement_structures.size()) {
            error = "typed body seal requires a complete statement structure index";
            return {};
        }
        for (const auto* statement : summary.statement_structure_keys) {
            if (!statement_structure_set.contains(statement)) {
                error = "typed body seal found a statement structure key outside the sealed structures";
                return {};
            }
        }
        for (const auto& fact : facts) {
            if (fact.owner == owner && fact.kind == CheckedBodyFact::Kind::Pattern && fact.pattern) {
                if (!fact.checked_type) {
                    error = "typed body seal found a pattern without a checked type";
                    return {};
                }
                if (result->pattern_index.contains(fact.pattern)) {
                    error = "typed body seal found a duplicate pattern fact";
                    return {};
                }
                Pattern sealed{};
                sealed.source = fact.pattern;
                sealed.kind = fact.pattern_kind;
                sealed.type = fact.checked_type;
                sealed.binding = fact.binding;
                if (fact.pattern_kind == ASTPatternKind::PATTERN_VARIANT) {
                    sealed.variant = fact.pattern_variant;
                    sealed.variant_is_type_pattern = fact.pattern_variant_is_type_pattern;
                    sealed.variant_inner = fact.pattern_variant_inner;
                    sealed.variant_inner_kind = fact.pattern_variant_inner_kind;
                }
                if (fact.pattern_kind == ASTPatternKind::PATTERN_TUPLE) {
                    sealed.variant_inner_has_rest = fact.pattern_variant_inner_has_rest;
                    sealed.variant_elements = fact.pattern_variant_elements;
                } else if (fact.pattern_kind == ASTPatternKind::PATTERN_STRUCT) {
                    sealed.variant_inner_has_rest = fact.pattern_variant_inner_has_rest;
                    sealed.variant_field_names = fact.pattern_variant_field_names;
                    sealed.variant_field_patterns = fact.pattern_variant_field_patterns;
                }
                result->pattern_index.emplace(fact.pattern, result->patterns.size());
                result->patterns.push_back(std::move(sealed));
                continue;
            }
            if (fact.owner != owner || fact.kind != CheckedBodyFact::Kind::Expression || !fact.expression)
                continue;
            if (!fact.checked_type) {
                error = "typed body seal found an expression fact without a checked type";
                return {};
            }
            if (result->expression_index.contains(fact.expression)) {
                error = "typed body seal found a duplicate expression fact";
                return {};
            }
            result->expression_index.emplace(fact.expression, result->expressions.size());
            result->expressions.push_back({fact.expression, fact.expression_kind, fact.checked_type,
                fact.binding, fact.call_target, fact.call_signature});
        }
        for (const auto& pattern : result->patterns) {
            if (pattern.variant_inner && !result->pattern_index.contains(pattern.variant_inner)) {
                error = "typed body seal found a variant payload pattern outside the checked product";
                return {};
            }
            for (const auto* child : pattern.variant_elements)
                if (!child || !result->pattern_index.contains(child)) {
                    error = "typed body seal found a tuple payload pattern outside the checked product";
                    return {};
                }
            for (const auto* child : pattern.variant_field_patterns)
                if (!child || !result->pattern_index.contains(child)) {
                    error = "typed body seal found a record payload pattern outside the checked product";
                    return {};
                }
        }
        for (auto& pattern : result->patterns) {
            if (pattern.variant_inner) {
                pattern.variant_inner_index = static_cast<std::uint32_t>(result->pattern_index.at(pattern.variant_inner));
            }
            pattern.variant_element_indices.reserve(pattern.variant_elements.size());
            for (const auto* child : pattern.variant_elements)
                pattern.variant_element_indices.push_back(static_cast<std::uint32_t>(result->pattern_index.at(child)));
            pattern.variant_field_pattern_indices.reserve(pattern.variant_field_patterns.size());
            for (const auto* child : pattern.variant_field_patterns)
                pattern.variant_field_pattern_indices.push_back(static_cast<std::uint32_t>(result->pattern_index.at(child)));
        }
        // Expression order is published at the semantic entry boundary. A
        // missing fact means the semantic owner failed to publish a complete
        // typed-body product. Do not recover fields from the source AST here:
        // that would make executable lowering depend on an unauthenticated
        // mutable representation and preserve the duplicate AST path.
        for (const auto* expression : summary.expression_order) {
            if (!expression || !result->expression_index.contains(expression)) {
                error = "typed body seal found an expression without a published semantic fact";
                return {};
            }
        }
        for (auto& structure : result->expression_structures) {
            const auto expression = result->expression_index.find(structure.expression);
            if (expression == result->expression_index.end() ||
                result->expressions[expression->second].kind != structure.kind) {
                error = "typed body seal found an expression structure with a mismatched semantic fact";
                return {};
            }
            // The copied type anchor is part of the immutable lowering
            // product; consumers must not recover it from the source node.
            structure.checked_type = result->expressions[expression->second].type;
            const auto validate_conversions = [&](const std::vector<CheckedConversionRecord>& conversions) {
                for (const auto& conversion : conversions)
                    if (!conversion.source_type || !conversion.target_type)
                        return false;
                return true;
            };
            if (!structure.conversion_chain_complete || !structure.storage_conversion_chain_complete ||
                !validate_conversions(structure.conversions) ||
                !validate_conversions(structure.storage_conversions)) {
                error = "typed body seal found an incomplete checked conversion chain";
                return {};
            }
            for (const auto* operand : structure.operands) {
                if (!operand || !result->expression_index.contains(operand)) {
                    error = "typed body seal found an operand without a published semantic fact";
                    error += " (owner=";
                    if (owner->name) error.append(owner->name, owner->name_length);
                    error += ", expression=" + std::to_string(reinterpret_cast<std::uintptr_t>(structure.expression));
                    error += ", operand=" + std::to_string(reinterpret_cast<std::uintptr_t>(operand));
                    if (operand) {
                        error += ", line=" + std::to_string(operand->location.line);
                        error += ", column=" + std::to_string(operand->location.column);
                        error += ", offset=" + std::to_string(operand->location.offset);
                    }
                    if (structure.expression && structure.expression->type == ASTExprType::EXPR_CALL) {
                        const auto* callee = structure.expression->as.call.callee;
                        error += ", callee=" + std::to_string(reinterpret_cast<std::uintptr_t>(callee));
                        if (callee) error += ", callee_kind=" + std::to_string(static_cast<unsigned>(callee->type));
                    }
                    error += ")";
                    return {};
                }
            }
        }
        result->expression_structure_indices.assign(result->expressions.size(), UINT32_MAX);
        for (std::size_t structure_index = 0;
             structure_index < result->expression_structures.size(); ++structure_index) {
            const auto expression = result->expression_index.find(
                result->expression_structures[structure_index].expression);
            if (expression == result->expression_index.end() ||
                structure_index > UINT32_MAX ||
                result->expression_structure_indices[expression->second] != UINT32_MAX) {
                error = "typed body seal found a non-unique expression structure identity";
                return {};
            }
            result->expression_structure_indices[expression->second] =
                static_cast<std::uint32_t>(structure_index);
        }
        for (const auto structure_index : result->expression_structure_indices) {
            if (structure_index == UINT32_MAX || structure_index >= result->expression_structures.size()) {
                error = "typed body seal found an expression without a direct structure identity";
                return {};
            }
        }
        for (auto& structure : result->expression_structures) {
            if (!structure.borrowable_access_chain_complete) {
                error = "typed body seal found an incomplete borrowability product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_ARRAY &&
                structure.operand_is_spread.size() != structure.operands.size()) {
                error = "typed body seal found an incomplete array spread product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_STRUCT &&
                (structure.field_names.size() != structure.operands.size() ||
                 structure.field_is_spread.size() != structure.operands.size())) {
                error = "typed body seal found an incomplete record shape product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_MATCH &&
                (structure.match_patterns.empty() ||
                 structure.match_patterns.size() != structure.match_values.size() ||
                 structure.match_patterns.size() != structure.match_bodies.size() ||
                 structure.match_patterns.size() != structure.match_is_block.size())) {
                error = "typed body seal found an incomplete match arm product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_CALL &&
                structure.call_has_callee_operand && structure.operands.empty()) {
                error = "typed body seal found a call callee flag without operand topology";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_LAMBDA) {
                structure.lambda_identity = &structure.expression->as.lambda;
                const auto lambda_index = result->lambda_structure_index.emplace(
                    &structure.expression->as.lambda,
                    static_cast<std::size_t>(&structure - result->expression_structures.data()));
                if (!lambda_index.second) {
                    error = "typed body seal found a duplicate lambda structure identity";
                    return {};
                }
                if (structure.lambda_formals.size() != structure.lambda_parameter_count ||
                    (structure.lambda_is_expression
                        ? (!structure.lambda_body_expression || structure.lambda_body_block)
                        : (!structure.lambda_body_block || structure.lambda_body_expression))) {
                    error = "typed body seal found an incomplete lambda body contract";
                    return {};
                }
                if (structure.lambda_is_expression) {
                    const auto body = result->expression_index.find(structure.lambda_body_expression);
                    if (body == result->expression_index.end() || body->second > UINT32_MAX) {
                        error = "typed body seal could not assign the lambda body expression identity";
                        return {};
                    }
                    structure.lambda_body_expression_index = static_cast<std::uint32_t>(body->second);
                    structure.lambda_body_statement_index = UINT32_MAX;
                } else {
                    const auto body = statement_ids.find(structure.lambda_body_block);
                    if (body == statement_ids.end()) {
                        error = "typed body seal could not assign the lambda body statement identity";
                        return {};
                    }
                    structure.lambda_body_statement_index = body->second;
                    structure.lambda_body_expression_index = UINT32_MAX;
                }
                // A lambda body is not an operand of the enclosing lambda
                // expression. Its facts remain managed by the current
                // authenticated owner summary until nested-body ownership is
                // made explicit in the durable typed-body format.
                for (const auto& formal : structure.lambda_formals) {
                    if (!formal.binding || !formal.type) {
                        error = "typed body seal found a lambda formal without a checked identity";
                        return {};
                    }
                }
                for (const auto& capture : structure.captures) {
                    if (!capture.binding) {
                        error = "typed body seal found a lambda capture without a checked binding";
                        return {};
                    }
                }
            }
            structure.operand_expression_indices.clear();
            structure.operand_expression_indices.reserve(structure.operands.size());
            for (const auto* operand : structure.operands) {
                const auto found = result->expression_index.find(operand);
                if (found == result->expression_index.end() || found->second > UINT32_MAX) {
                    error = "typed body seal found an operand outside the checked expression product (owner=" +
                        std::to_string(static_cast<unsigned>(structure.kind)) + ", operand=" +
                        std::to_string(static_cast<unsigned>(operand ? operand->type : ASTExprType::EXPR_INTEGER)) +
                        ", offset=" + std::to_string(operand ? operand->location.offset : 0) + ")";
                    return {};
                }
                structure.operand_expression_indices.push_back(static_cast<std::uint32_t>(found->second));
            }
            structure.checked_argument_expression_indices.clear();
            structure.checked_argument_expression_indices.reserve(structure.checked_arguments.size());
            for (const auto* argument : structure.checked_arguments) {
                const auto found = result->expression_index.find(argument);
                if (found == result->expression_index.end() || found->second > UINT32_MAX) {
                    error = "typed body seal found a normalized call argument outside the checked expression product";
                    return {};
                }
                structure.checked_argument_expression_indices.push_back(static_cast<std::uint32_t>(found->second));
            }
            if (structure.kind == ASTExprType::EXPR_CALL &&
                structure.checked_argument_expression_indices.size() != structure.call_checked_argument_count) {
                error = "typed body seal found an incomplete normalized call argument product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_MATCH) {
                structure.match_pattern_indices.clear();
                structure.match_value_expression_indices.clear();
                structure.match_body_statement_indices.clear();
                structure.match_pattern_indices.reserve(structure.match_patterns.size());
                structure.match_value_expression_indices.reserve(structure.match_values.size());
                structure.match_body_statement_indices.reserve(structure.match_bodies.size());
                for (std::size_t index = 0; index < structure.match_patterns.size(); ++index) {
                    const auto* pattern = structure.match_patterns[index];
                    const auto pattern_found = result->pattern_index.find(pattern);
                    if (!pattern || pattern_found == result->pattern_index.end() || pattern_found->second > UINT32_MAX) {
                        error = "typed body seal found a match pattern outside the checked product";
                        return {};
                    }
                    structure.match_pattern_indices.push_back(static_cast<std::uint32_t>(pattern_found->second));
                    const auto* value = structure.match_values[index];
                    if (value) {
                        const auto value_found = result->expression_index.find(value);
                        if (value_found == result->expression_index.end() || value_found->second > UINT32_MAX) {
                            error = "typed body seal found a match value outside the checked product";
                            return {};
                        }
                        structure.match_value_expression_indices.push_back(static_cast<std::uint32_t>(value_found->second));
                    } else structure.match_value_expression_indices.push_back(UINT32_MAX);
                    const auto* body = structure.match_bodies[index];
                    if (body) {
                        const auto body_found = result->statement_structure_index.find(body);
                        if (body_found == result->statement_structure_index.end() || body_found->second > UINT32_MAX) {
                            error = "typed body seal found a match body outside the checked product";
                            return {};
                        }
                        structure.match_body_statement_indices.push_back(static_cast<std::uint32_t>(body_found->second));
                    } else structure.match_body_statement_indices.push_back(UINT32_MAX);
                }
            }
        }
        for (auto& structure : result->statement_structures) {
            const auto statement = statement_ids.find(structure.statement);
            if (statement == statement_ids.end() ||
                result->statements[statement->second].kind != structure.kind) {
                error = "typed body seal found a statement structure with a mismatched semantic fact";
                return {};
            }
            const auto validate_expression = [&](const ASTExpr* expression) {
                return !expression || result->expression_index.contains(expression);
            };
            const auto seal_expression_index = [&](const ASTExpr* expression, std::uint32_t& index) {
                if (!expression) {
                    index = UINT32_MAX;
                    return true;
                }
                const auto found = result->expression_index.find(expression);
                if (found == result->expression_index.end() || found->second > UINT32_MAX) return false;
                index = static_cast<std::uint32_t>(found->second);
                return true;
            };
            if (!validate_expression(structure.primary_expression) ||
                !validate_expression(structure.secondary_expression) ||
                !validate_expression(structure.tertiary_expression)) {
                error = "typed body seal found a statement expression without a published semantic fact";
                return {};
            }
            if (!seal_expression_index(structure.primary_expression, structure.primary_expression_index) ||
                !seal_expression_index(structure.secondary_expression, structure.secondary_expression_index) ||
                !seal_expression_index(structure.tertiary_expression, structure.tertiary_expression_index)) {
                error = "typed body seal could not assign a statement expression identity";
                return {};
            }
            if (structure.kind == ASTStmtType::STMT_DECL) {
                if (!structure.declaration || !structure.declaration_binding ||
                    !structure.declaration_type ||
                    structure.declaration_kind != ASTDeclType::DECL_VARIABLE) {
                    error = "typed body seal found an incomplete declaration product";
                    error += " (owner=";
                    if (owner->name) error.append(owner->name, owner->name_length);
                    error += ", kind=" + std::to_string(static_cast<unsigned>(structure.declaration_kind));
                    if (structure.declaration && structure.declaration->type == ASTDeclType::DECL_VARIABLE &&
                        structure.declaration->as.var.name) {
                        error += ", name=";
                        error.append(structure.declaration->as.var.name,
                                     structure.declaration->as.var.name_length);
                    }
                    error += ")";
                    return {};
                }
                if (structure.declaration_initializer &&
                    !result->expression_index.contains(structure.declaration_initializer)) {
                    error = "typed body seal found a declaration initializer outside the checked product";
                    return {};
                }
                if (!seal_expression_index(structure.declaration_initializer,
                                            structure.declaration_initializer_expression_index)) {
                    error = "typed body seal could not assign a declaration initializer identity";
                    return {};
                }
            }
            if (structure.kind == ASTStmtType::STMT_FOR_IN) {
                if (!structure.range_start ||
                    (structure.range_is_explicit && !structure.range_end)) {
                    error = "typed body seal found an incomplete for-in range product";
                    return {};
                }
                if (!result->expression_index.contains(structure.range_start) ||
                    (structure.range_end && !result->expression_index.contains(structure.range_end))) {
                    error = "typed body seal found a for-in range outside the checked product";
                    return {};
                }
                if (!seal_expression_index(structure.range_start, structure.range_start_expression_index) ||
                    !seal_expression_index(structure.range_end, structure.range_end_expression_index)) {
                    error = "typed body seal could not assign a for-in range identity";
                    return {};
                }
            }
            if (structure.pattern && !result->pattern_index.contains(structure.pattern)) {
                error = "typed body seal found a statement pattern without a published semantic fact";
                return {};
            }
        }
        result->statement_structure_indices.assign(result->statements.size(), UINT32_MAX);
        for (std::size_t structure_index = 0;
             structure_index < result->statement_structures.size(); ++structure_index) {
            const auto statement = statement_ids.find(result->statement_structures[structure_index].statement);
            if (statement == statement_ids.end() || structure_index > UINT32_MAX ||
                result->statement_structure_indices[statement->second] != UINT32_MAX) {
                error = "typed body seal found a non-unique statement structure identity";
                return {};
            }
            result->statement_structure_indices[statement->second] =
                static_cast<std::uint32_t>(structure_index);
        }
        for (const auto structure_index : result->statement_structure_indices) {
            if (structure_index == UINT32_MAX || structure_index >= result->statement_structures.size()) {
                error = "typed body seal found a statement without a direct structure identity";
                return {};
            }
        }
        if (!summary.statements.empty() && result->statements.empty()) {
            error = "typed body seal produced no structural statements";
            return {};
        }
        if (result->statement_structures.size() != summary.statements.size()) {
            error = "typed body seal lost a checked statement structure entry";
            return {};
        }
        if (expression_structure_set.size() != expression_set.size() ||
            statement_structure_set.size() != statement_set.size()) {
            error = "typed body seal requires complete expression and statement structures";
            return {};
        }
        if (result->expression_order.size() != summary.expression_order.size()) {
            error = "typed body seal lost a checked expression order entry";
            return {};
        }
        if (result->expression_structures.size() != summary.expression_order.size()) {
            error = "typed body seal lost a checked expression structure entry";
            return {};
        }
        return result;
    }
};
