#pragma once

#include "vj/checked_body_fact.hpp"
#include "vj/type_view.hpp"
#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>
#include <unordered_map>
#include <chrono>

// Immutable semantic body product. Source pointers are retained only as
// provenance during the C++ migration; consumers must use the copied checked
// fields and the sealed structural indexes instead of re-running semantic
// discovery.
struct CheckedBodySealTiming final {
    double expression_order_ms = 0.0;
    double structure_copy_ms = 0.0;
    double statement_index_ms = 0.0;
    double fact_index_ms = 0.0;
    double topology_finalize_ms = 0.0;
    double expression_structure_index_ms = 0.0;
    double statement_structure_index_ms = 0.0;
    double expression_topology_ms = 0.0;
    double statement_topology_ms = 0.0;
    double discovery_index_ms = 0.0;
};

struct CheckedTypedBody final {
    // Package materialization owns projected compiler symbol metadata here.
    // Types still borrow the retained loader/TypeContext generation.
    std::shared_ptr<const void> metadata_owner;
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
        std::uint32_t parent_index = UINT32_MAX;
    };
    struct CleanupRegion final {
        // All identities are indices into this sealed body; no source pointer
        // is needed by a lowering or runtime consumer.
        std::uint32_t statement_index = UINT32_MAX;
        std::uint32_t body_statement_index = UINT32_MAX;
        std::uint32_t parent_statement_index = UINT32_MAX;
    };
    struct Pattern final {
        const ASTPattern* source = nullptr;
        ASTPatternKind kind = ASTPatternKind::PATTERN_WILDCARD;
        const Type* type = nullptr;
        const Symbol* binding = nullptr;
        const ASTExpr* literal_expression = nullptr;
        const ASTExpr* range_start_expression = nullptr;
        const ASTExpr* range_end_expression = nullptr;
        const ASTExpr* guard_condition_expression = nullptr;
        std::uint32_t literal_expression_index = UINT32_MAX;
        std::uint32_t range_start_expression_index = UINT32_MAX;
        std::uint32_t range_end_expression_index = UINT32_MAX;
        std::uint32_t guard_condition_expression_index = UINT32_MAX;
        bool range_inclusive = false;
        std::vector<const ASTPattern*> alternatives;
        std::vector<std::uint32_t> alternative_pattern_indices;
        // Variant identity and payload topology are copied at seal time. The
        // source pointer is provenance only; typed lowering must not reread
        // ASTPattern's mutable union.
        const Symbol* variant = nullptr;
        bool variant_is_type_pattern = false;
        // Nested variant payload or array/record rest pattern.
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

    struct Lambda final {
        const ASTLambdaExpr* identity = nullptr;
        std::size_t source_offset = 0;
        std::uint32_t expression_index = UINT32_MAX;
    };
    std::vector<const Type*> discovery_roots;
    std::vector<const Symbol*> discovery_bindings;
    std::unordered_map<unsigned, const Type*> host_signatures;
    std::vector<std::uint32_t> callable_expression_indices;
    std::vector<Lambda> discovery_lambdas;

    const ASTFuncDecl* owner = nullptr;
    CheckedFunctionEntry function_entry;
    const ASTDecl* initializer_owner = nullptr;
    std::uint32_t root_expression_index = UINT32_MAX;
    std::vector<Expression> expressions;
    // Stable semantic order over sealed expression identities.
    std::vector<std::uint32_t> expression_order_indices;
    std::vector<CheckedExpressionStructure> expression_structures;
    // Direct expression-id to structure identity.  Sealed lowering must not
    // rediscover this relation through source-pointer hash lookups.
    std::vector<std::uint32_t> expression_structure_indices;
    std::vector<Statement> statements;
    std::vector<CheckedStatementStructure> statement_structures;
    // Canonical lexical cleanup registrations, emitted in sealed statement
    // order. Artifact/runtime transport must preserve this vector before
    // cleanup execution can be admitted.
    std::vector<CleanupRegion> cleanup_regions;
    // Direct checked statement identity used by recursive lowering.
    std::vector<std::uint32_t> statement_structure_indices;
    std::vector<Pattern> patterns;

    static std::shared_ptr<const CheckedTypedBody> seal(
        const ASTFuncDecl* owner,
        const CheckedBodySummary& summary,
        std::span<const CheckedBodyFact> facts,
        std::string& error, const ASTDecl* initializer_owner = nullptr,
        CheckedBodySealTiming* timing = nullptr) {
        error.clear();
        if ((owner == nullptr) == (initializer_owner == nullptr) ||
            summary.initializer_owner != initializer_owner || summary.statements.size() != summary.control_flow.size() ||
            summary.statement_ids.size() != summary.statements.size()) {
            error = "typed body seal requires a complete checked statement index";
            return {};
        }
        // Semantic checking already publishes the canonical dense statement
        // IDs in source order. Validate and reuse that immutable owner map;
        // rebuilding it here duplicates a full allocation and hash insertion
        // pass on every checked body.
        for (std::size_t index = 0; index < summary.statements.size(); ++index) {
            const auto* statement = summary.statements[index];
            const auto id = statement ? summary.statement_ids.find(statement) : summary.statement_ids.end();
            if (!statement || index > UINT32_MAX || id == summary.statement_ids.end() ||
                id->second != index) {
                error = "typed body seal requires a unique checked statement index";
                return {};
            }
            if (summary.control_flow[index].statement != statement ||
                summary.control_flow[index].kind != statement->type) {
                error = "typed body seal found a statement/control-flow mismatch";
                return {};
            }
        }
        auto result = std::make_shared<CheckedTypedBody>();
        result->owner = owner;
        result->initializer_owner = initializer_owner;
        const auto expression_order_started = std::chrono::steady_clock::now();
        std::unordered_map<const ASTLambdaExpr*, std::size_t> lambda_structure_index;
        std::unordered_map<const ASTPattern*, std::size_t> pattern_index;
        result->expression_structures.reserve(summary.expression_structures.size());
        result->statements.reserve(summary.control_flow.size());
        std::size_t expression_fact_count = 0;
        std::size_t pattern_fact_count = 0;
        for (const auto& fact : facts) {
            if (fact.owner != owner) continue;
            if (fact.kind == CheckedBodyFact::Kind::Expression && fact.expression) ++expression_fact_count;
            if (fact.kind == CheckedBodyFact::Kind::Pattern && fact.pattern) ++pattern_fact_count;
        }
        result->expressions.reserve(expression_fact_count);
        result->patterns.reserve(pattern_fact_count);
        pattern_index.reserve(pattern_fact_count);
        // These index vectors are populated once below from immutable summary
        // cardinalities. Reserve them before sealing so source-cold lowering
        // does not repeatedly grow the same checked-body buffers while the
        // semantic product is being copied into its runtime-owned form.
        result->expression_order_indices.assign(summary.expression_order.size(), UINT32_MAX);
        result->statement_structure_indices.reserve(summary.statements.size());
        result->callable_expression_indices.reserve(summary.callable_uses.size());
        result->discovery_lambdas.reserve(summary.lambda_bodies.size());
        if (summary.expression_order.size() != summary.expression_structures.size()) {
            error = "typed body seal lost a checked expression structure entry";
            return {};
        }
        if (timing) timing->expression_order_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - expression_order_started).count();
        if (summary.expression_structure_index.size() != summary.expression_structures.size()) {
            error = "typed body seal requires a complete expression structure index";
            return {};
        }
        const auto expression_structure_copy_started = std::chrono::steady_clock::now();
        result->expression_structures = summary.expression_structures;
        if (timing) timing->structure_copy_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - expression_structure_copy_started).count();
        const auto expression_structure_index_started = std::chrono::steady_clock::now();
        // Semantic registration appends each expression to expression_order
        // and expression_structures at the same index. Authenticate that
        // each ordinal against the canonical map. Matching cardinalities
        // and ordinals prove uniqueness without a separate order index.
        for (std::size_t index = 0; index < result->expression_structures.size(); ++index) {
            const auto* expression = result->expression_structures[index].expression;
            const auto admitted = summary.expression_structure_index.find(expression);
            if (!expression || summary.expression_order[index] != expression ||
                admitted == summary.expression_structure_index.end() || admitted->second.structure != index) {
                error = "typed body seal found an invalid expression structure index";
                return {};
            }
        }
        if (timing) timing->expression_structure_index_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - expression_structure_index_started).count();
        for (const auto& fact : summary.control_flow)
            result->statements.push_back({fact.statement, fact.parent, fact.kind, fact.ordinal});
        for (auto& statement : result->statements) {
            if (!statement.parent) continue;
            const auto parent = summary.statement_ids.find(statement.parent);
            if (parent == summary.statement_ids.end()) {
                error = "typed body seal found an absent statement parent"; return {};
            }
            statement.parent_index = parent->second;
        }
        if (owner) {
            const auto& entry = summary.function_entry;
            const auto root = summary.statement_ids.find(entry.root);
            if (!entry.published || entry.owner != owner || !entry.signature ||
                entry.signature->kind != TypeKind::TYPE_FUNCTION ||
                entry.signature->as.function.param_count != entry.formals.size() || root == summary.statement_ids.end() ||
                result->statements[root->second].parent || entry.formals.size() > UINT32_MAX) {
                error = "typed body seal requires a declaration-owned checked callable entry";
                return {};
            }
            std::unordered_set<const Symbol*> bindings;
            for (const auto& formal : entry.formals) {
                if (!formal.binding || !formal.type || !bindings.insert(formal.binding).second ||
                    (formal.alias && !bindings.insert(formal.alias).second)) {
                    error = "typed body seal requires unique checked callable formals";
                    return {};
                }
            }
            result->function_entry = entry;
            result->function_entry.root_statement_index = root->second;
        }
        const auto statement_structure_copy_started = std::chrono::steady_clock::now();
        result->statement_structures = summary.statement_structures;
        if (timing) timing->structure_copy_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - statement_structure_copy_started).count();
        const auto statement_structure_index_started = std::chrono::steady_clock::now();
        if (!summary.lambda_bodies.empty())
            lambda_structure_index.reserve(summary.lambda_bodies.size());
        result->statement_structure_indices.assign(result->statements.size(), UINT32_MAX);
        for (std::size_t index = 0; index < result->statement_structures.size(); ++index) {
            auto& structure = result->statement_structures[index];
            const auto owner_id = summary.statement_ids.find(structure.statement);
            if (owner_id == summary.statement_ids.end() ||
                result->statements[owner_id->second].kind != structure.kind) {
                error = "typed body seal found a statement structure with a mismatched semantic fact";
                return {};
            }
            auto& structure_index = result->statement_structure_indices[owner_id->second];
            if (index >= UINT32_MAX || structure_index != UINT32_MAX) {
                error = "typed body seal found a duplicate statement structure owner";
                return {};
            }
            structure_index = static_cast<std::uint32_t>(index);
            structure.child_statement_indices.clear();
            structure.child_statement_indices.reserve(structure.children.size());
            for (const auto* child : structure.children) {
                const auto found = summary.statement_ids.find(child);
                if (found == summary.statement_ids.end()) {
                    error = "typed body seal found a statement child outside the checked statement product";
                    return {};
                }
                structure.child_statement_indices.push_back(found->second);
            }
            // Defer is a cleanup registration, so its body must be captured
            // as exactly one checked child before any lowering backend sees
            // the product.  Keeping this invariant at the checked-product
            // boundary prevents a backend from guessing cleanup ownership or
            // consulting the source AST again.
            if (structure.kind == ASTStmtType::STMT_DEFER &&
                structure.child_statement_indices.size() != 1) {
                error = "typed body seal requires a defer statement with exactly one checked cleanup body";
                return {};
            }
            if (structure.kind == ASTStmtType::STMT_DEFER) {
                const auto child_id = structure.child_statement_indices.front();
                if (child_id >= result->statements.size() ||
                    result->statements[child_id].parent_index != owner_id->second ||
                    child_id == owner_id->second) {
                    error = "typed body seal requires a defer cleanup body owned by its defer statement";
                    return {};
                }
                result->cleanup_regions.push_back({
                    owner_id->second, child_id,
                    result->statements[owner_id->second].parent_index});
            }
        }
        if (result->statement_structures.size() != result->statements.size()) {
            error = "typed body seal requires a complete statement structure index";
            return {};
        }
        if (timing) timing->statement_structure_index_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - statement_structure_index_started).count();
        const auto fact_index_started = std::chrono::steady_clock::now();
        for (const auto& fact : facts) {
            if (fact.owner == owner && fact.kind == CheckedBodyFact::Kind::Pattern && fact.pattern) {
                if (!fact.checked_type) {
                    error = "typed body seal found a pattern without a checked type";
                    return {};
                }
                if (!fact.pattern_topology) {
                    error = "typed body seal found a pattern without checked topology";
                    return {};
                }
                const auto& topology = *fact.pattern_topology;
                const bool pattern_inserted =
                    pattern_index.emplace(fact.pattern, result->patterns.size()).second;
                if (!pattern_inserted) {
                    error = "typed body seal found a duplicate pattern fact";
                    return {};
                }
                Pattern sealed{};
                sealed.source = fact.pattern;
                sealed.kind = topology.pattern_kind;
                sealed.type = fact.checked_type;
                sealed.binding = fact.binding;
                sealed.literal_expression = topology.pattern_literal_expression;
                sealed.range_start_expression = topology.pattern_range_start;
                sealed.range_end_expression = topology.pattern_range_end;
                sealed.guard_condition_expression = topology.pattern_guard_condition;
                sealed.range_inclusive = topology.pattern_range_inclusive;
                sealed.alternatives = topology.pattern_alternatives;
                if (topology.pattern_kind == ASTPatternKind::PATTERN_VARIANT) {
                    sealed.variant = topology.pattern_variant;
                    sealed.variant_is_type_pattern = topology.pattern_variant_is_type_pattern;
                    sealed.variant_inner = topology.pattern_variant_inner;
                    sealed.variant_inner_kind = topology.pattern_variant_inner_kind;
                }
                if (topology.pattern_kind == ASTPatternKind::PATTERN_ARRAY ||
                    topology.pattern_kind == ASTPatternKind::PATTERN_TUPLE) {
                    sealed.variant_inner_has_rest = topology.pattern_variant_inner_has_rest;
                    sealed.variant_inner = topology.pattern_variant_inner;
                    sealed.variant_elements = topology.pattern_variant_elements;
                } else if (topology.pattern_kind == ASTPatternKind::PATTERN_STRUCT) {
                    sealed.variant_inner_has_rest = topology.pattern_variant_inner_has_rest;
                    sealed.variant_inner = topology.pattern_variant_inner;
                    sealed.variant_field_names = topology.pattern_variant_field_names;
                    sealed.variant_field_patterns = topology.pattern_variant_field_patterns;
                }
                result->patterns.push_back(std::move(sealed));
                continue;
            }
            if (fact.owner != owner || fact.kind != CheckedBodyFact::Kind::Expression || !fact.expression)
                continue;
            if (!fact.checked_type) {
                error = "typed body seal found an expression fact without a checked type";
                return {};
            }
            const auto position = summary.expression_structure_index.find(fact.expression);
            if (position == summary.expression_structure_index.end()) {
                error = "typed body seal found an expression fact outside the checked topology";
                return {};
            }
            auto& id = result->expression_order_indices[position->second.structure];
            if (id != UINT32_MAX) {
                error = "typed body seal found a duplicate expression fact";
                return {};
            }
            if (result->expressions.size() >= UINT32_MAX) {
                error = "typed body expression order exceeds index limits";
                return {};
            }
            id = static_cast<std::uint32_t>(result->expressions.size());
            result->expressions.push_back({fact.expression, fact.expression_kind, fact.checked_type,
                fact.binding, fact.call_target, fact.call_signature});
        }
        if (timing) timing->fact_index_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - fact_index_started).count();
        for (const auto& pattern : result->patterns) {
            if (pattern.variant_inner && !pattern_index.contains(pattern.variant_inner)) {
                error = "typed body seal found a variant payload pattern outside the checked product";
                return {};
            }
            for (const auto* child : pattern.variant_elements)
                if (!child || !pattern_index.contains(child)) {
                    error = "typed body seal found a tuple payload pattern outside the checked product";
                    return {};
                }
            for (const auto* child : pattern.variant_field_patterns)
                if (!child || !pattern_index.contains(child)) {
                    error = "typed body seal found a record payload pattern outside the checked product";
                    return {};
                }
        }
        for (auto& pattern : result->patterns) {
            pattern.alternative_pattern_indices.reserve(pattern.alternatives.size());
            for (const auto* alternative : pattern.alternatives) {
                if (!alternative || !pattern_index.contains(alternative) ||
                    pattern_index.at(alternative) > UINT32_MAX) {
                    error = "typed body seal found an OR-pattern alternative outside the checked product";
                    return {};
                }
                pattern.alternative_pattern_indices.push_back(
                    static_cast<std::uint32_t>(pattern_index.at(alternative)));
            }
            if (pattern.variant_inner) {
                pattern.variant_inner_index = static_cast<std::uint32_t>(pattern_index.at(pattern.variant_inner));
            }
            pattern.variant_element_indices.reserve(pattern.variant_elements.size());
            for (const auto* child : pattern.variant_elements)
                pattern.variant_element_indices.push_back(static_cast<std::uint32_t>(pattern_index.at(child)));
            pattern.variant_field_pattern_indices.reserve(pattern.variant_field_patterns.size());
            for (const auto* child : pattern.variant_field_patterns)
                pattern.variant_field_pattern_indices.push_back(static_cast<std::uint32_t>(pattern_index.at(child)));
        }
        // Expression order is published at the semantic entry boundary. A
        // missing fact means the semantic owner failed to publish a complete
        // typed-body product. Do not recover fields from the source AST here:
        // that would make executable lowering depend on an unauthenticated
        // mutable representation and preserve the duplicate AST path.
        for (const auto id : result->expression_order_indices) {
            if (id == UINT32_MAX) {
                error = "typed body seal found an expression without a published semantic fact";
                return {};
            }
        }
        const auto expression_id = [&](const ASTExpr* expression) {
            const auto found = summary.expression_structure_index.find(expression);
            return found == summary.expression_structure_index.end() ? UINT32_MAX
                : result->expression_order_indices[found->second.structure];
        };
        for (auto& pattern : result->patterns) {
            const auto publish_expression = [&](const ASTExpr* expression, std::uint32_t& destination) {
                if (!expression) return true;
                const auto id = expression_id(expression);
                if (id == UINT32_MAX) return false;
                destination = id;
                return true;
            };
            if (!publish_expression(pattern.literal_expression, pattern.literal_expression_index) ||
                !publish_expression(pattern.range_start_expression, pattern.range_start_expression_index) ||
                !publish_expression(pattern.range_end_expression, pattern.range_end_expression_index) ||
                !publish_expression(pattern.guard_condition_expression, pattern.guard_condition_expression_index)) {
                error = "typed body seal found pattern expression outside the checked expression product";
                return {};
            }
        }
        const auto topology_finalize_started = std::chrono::steady_clock::now();
        result->expression_structure_indices.assign(result->expressions.size(), UINT32_MAX);
        for (std::size_t structure_index = 0;
             structure_index < result->expression_structures.size(); ++structure_index) {
            auto& structure = result->expression_structures[structure_index];
            if (structure.kind == ASTExprType::EXPR_CALL && !structure.valid_call_instantiation()) {
                error = "typed body seal found an incomplete checked call instantiation";
                return {};
            }
            const auto expression = result->expression_order_indices[structure_index];
            if (result->expressions[expression].kind != structure.kind) {
                error = "typed body seal found an expression structure with a mismatched semantic fact";
                return {};
            }
            if (structure_index > UINT32_MAX ||
                result->expression_structure_indices[expression] != UINT32_MAX) {
                error = "typed body seal found a non-unique expression structure identity";
                return {};
            }
            result->expression_structure_indices[expression] =
                static_cast<std::uint32_t>(structure_index);
            // The copied type anchor is part of the immutable lowering
            // product; consumers must not recover it from the source node.
            structure.checked_type = result->expressions[expression].type;
            structure.source_offset = structure.expression->location.offset;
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
            structure.operand_expression_indices.clear();
            structure.operand_expression_indices.reserve(structure.operands.size());
            for (const auto* operand : structure.operands) {
                const auto id = expression_id(operand);
                if (id == UINT32_MAX) {
                    error = "typed body seal found an operand without a published semantic fact";
                    error += " (owner=";
                    if (owner && owner->name) error.append(owner->name, owner->name_length);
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
                structure.operand_expression_indices.push_back(id);
            }
        }
        const auto expression_topology_started = std::chrono::steady_clock::now();
        for (const auto structure_index : result->expression_structure_indices) {
            if (structure_index == UINT32_MAX || structure_index >= result->expression_structures.size()) {
                error = "typed body seal found an expression without a direct structure identity";
                return {};
            }
        }
        if (timing) timing->expression_topology_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - expression_topology_started).count();
        for (auto& structure : result->expression_structures) {
            if (!structure.borrowable_access_chain_complete) {
                error = "typed body seal found an incomplete borrowability product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_INTERPOLATED &&
                (structure.template_parts.size() != structure.template_part_is_expression.size() ||
                 static_cast<std::size_t>(std::count(structure.template_part_is_expression.begin(),
                     structure.template_part_is_expression.end(), true)) != structure.operands.size())) {
                error = "typed body seal found an incomplete template product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_ARRAY &&
                structure.operand_is_spread.size() != structure.operands.size()) {
                error = "typed body seal found an incomplete array spread product";
                return {};
            }
            if ((structure.kind == ASTExprType::EXPR_STRUCT ||
                 structure.kind == ASTExprType::EXPR_OBJECT) &&
                (structure.field_names.size() != structure.operands.size() ||
                 structure.field_is_spread.size() != structure.operands.size())) {
                error = "typed body seal found incomplete object field topology";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_MATCH && structure.match_arms.empty()) {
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
                const auto lambda_index = lambda_structure_index.emplace(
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
                if (structure.lambda_asynchronous) {
                    const auto* function = structure.checked_type
                        ? vj::TypeView(structure.checked_type).as_function() : nullptr;
                    const auto* task = function && function->return_type
                        ? vj::TypeView(function->return_type).as_task() : nullptr;
                    if (!task || !task->result_type) {
                        error = "typed body seal found an async lambda without a Task result";
                        return {};
                    }
                }
                if (structure.lambda_is_expression) {
                    const auto body = expression_id(structure.lambda_body_expression);
                    if (body == UINT32_MAX) {
                        error = "typed body seal could not assign the lambda body expression identity";
                        return {};
                    }
                    structure.lambda_body_expression_index = body;
                    structure.lambda_body_statement_index = UINT32_MAX;
                } else {
                    const auto body = summary.statement_ids.find(structure.lambda_body_block);
                    if (body == summary.statement_ids.end()) {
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
            structure.checked_argument_expression_indices.clear();
            structure.checked_argument_expression_indices.reserve(structure.checked_arguments.size());
            for (const auto* argument : structure.checked_arguments) {
                const auto found = expression_id(argument);
                if (found == UINT32_MAX) {
                    error = "typed body seal found a normalized call argument outside the checked expression product";
                    return {};
                }
                structure.checked_argument_expression_indices.push_back(found);
            }
            if (structure.kind == ASTExprType::EXPR_CALL &&
                structure.checked_argument_expression_indices.size() != structure.call_checked_argument_count) {
                error = "typed body seal found an incomplete normalized call argument product";
                return {};
            }
            if (structure.kind == ASTExprType::EXPR_MATCH) {
                for (auto& arm : structure.match_arms) {
                    const auto* pattern = arm.pattern;
                    if (arm.is_block ? (!arm.body || arm.value) : (!arm.value || arm.body)) {
                        error = "typed body seal found an incomplete match arm product";
                        return {};
                    }
                    const auto pattern_found = pattern_index.find(pattern);
                    if (!pattern || pattern_found == pattern_index.end() || pattern_found->second > UINT32_MAX) {
                        error = "typed body seal found a match pattern outside the checked product";
                        return {};
                    }
                    arm.pattern_index = static_cast<std::uint32_t>(pattern_found->second);
                    const auto* value = arm.value;
                    if (value) {
                        const auto value_found = expression_id(value);
                        if (value_found == UINT32_MAX) {
                            error = "typed body seal found a match value outside the checked product";
                            return {};
                        }
                        arm.value_index = value_found;
                    } else arm.value_index = UINT32_MAX;
                    const auto* body = arm.body;
                    if (body) {
                        const auto body_found = summary.statement_ids.find(body);
                        if (body_found == summary.statement_ids.end()) {
                            error = "typed body seal found a match body outside the checked product";
                            return {};
                        }
                        arm.body_index = body_found->second;
                    } else arm.body_index = UINT32_MAX;
                }
            }
            structure.assignment_pattern_index = UINT32_MAX;
            if (structure.kind == ASTExprType::EXPR_DESTRUCT_ASSIGN) {
                const auto pattern = pattern_index.find(structure.assignment_pattern);
                if (!structure.assignment_pattern || pattern == pattern_index.end() ||
                    pattern->second > UINT32_MAX) {
                    error = "typed body seal found a destructuring assignment without a sealed pattern";
                    return {};
                }
                structure.assignment_pattern_index = static_cast<std::uint32_t>(pattern->second);
            }
        }
        for (auto& structure : result->statement_structures) {
            const auto seal_expression_index = [&](const ASTExpr* expression, std::uint32_t& index) {
                if (!expression) {
                    index = UINT32_MAX;
                    return true;
                }
                const auto found = expression_id(expression);
                if (found == UINT32_MAX) return false;
                index = found;
                return true;
            };
            if (!seal_expression_index(structure.primary_expression, structure.primary_expression_index) ||
                !seal_expression_index(structure.secondary_expression, structure.secondary_expression_index) ||
                !seal_expression_index(structure.tertiary_expression, structure.tertiary_expression_index)) {
                error = "typed body seal found a statement expression without a published semantic fact";
                return {};
            }
            if (structure.kind == ASTStmtType::STMT_DECL) {
                const bool variable_complete = structure.declaration_kind == ASTDeclType::DECL_VARIABLE &&
                    structure.declaration_binding && structure.declaration_type;
                const bool destructure_complete = structure.declaration_kind == ASTDeclType::DECL_DESTRUCTURE &&
                    structure.pattern && structure.declaration_initializer;
                if (!structure.declaration || (!variable_complete && !destructure_complete)) {
                    error = "typed body seal found an incomplete declaration product";
                    error += " (owner=";
                    if (owner && owner->name) error.append(owner->name, owner->name_length);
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
                if (!seal_expression_index(structure.declaration_initializer,
                                            structure.declaration_initializer_expression_index)) {
                    error = "typed body seal found a declaration initializer outside the checked product";
                    return {};
                }
            }
            if (structure.kind == ASTStmtType::STMT_FOR_IN) {
                if (!structure.range_start ||
                    (structure.range_is_explicit && !structure.range_end)) {
                    error = "typed body seal found an incomplete for-in range product";
                    return {};
                }
                if (!seal_expression_index(structure.range_start, structure.range_start_expression_index) ||
                    !seal_expression_index(structure.range_end, structure.range_end_expression_index)) {
                    error = "typed body seal found a for-in range outside the checked product";
                    return {};
                }
            }
            structure.pattern_index = UINT32_MAX;
            if (structure.pattern) {
                const auto pattern = pattern_index.find(structure.pattern);
                if (pattern == pattern_index.end() || pattern->second > UINT32_MAX) {
                    error = "typed body seal found a statement pattern without a published semantic fact";
                    return {};
                }
                structure.pattern_index = static_cast<std::uint32_t>(pattern->second);
            }
        }
        const auto statement_topology_started = std::chrono::steady_clock::now();
        for (const auto structure_index : result->statement_structure_indices) {
            if (structure_index == UINT32_MAX || structure_index >= result->statement_structures.size()) {
                error = "typed body seal found a statement without a direct structure identity";
                return {};
            }
        }
        if (timing) timing->statement_topology_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - statement_topology_started).count();
        if (!summary.statements.empty() && result->statements.empty()) {
            error = "typed body seal produced no structural statements";
            return {};
        }
        const auto discovery_index_started = std::chrono::steady_clock::now();
        result->discovery_roots = summary.roots;
        result->host_signatures = summary.host_signatures;
        std::unordered_set<const Symbol*> bindings;
        const auto binding = [&](const Symbol* value) {
            if (value && bindings.insert(value).second) result->discovery_bindings.push_back(value);
        };
        for (const auto& fact : facts) { binding(fact.binding); binding(fact.call_target); }
        for (const auto& structure : result->expression_structures) {
            binding(structure.binding); binding(structure.call_target);
            for (const auto& capture : structure.captures) binding(capture.binding);
        }
        for (const auto& structure : result->statement_structures)
            for (const auto& clause : structure.catch_clauses) binding(clause.binding);
        std::unordered_set<std::uint32_t> callable_ids;
        for (const auto* use : summary.callable_uses) {
            const auto found = summary.expression_structure_index.find(use);
            const auto expression = expression_id(use);
            if (!use || found == summary.expression_structure_index.end() || found->second.structure > UINT32_MAX ||
                expression == UINT32_MAX ||
                !result->expression_structures[found->second.structure].binding ||
                !callable_ids.insert(static_cast<std::uint32_t>(found->second.structure)).second) {
                error = "typed body seal found an invalid callable discovery identity";
                return {};
            }
            result->callable_expression_indices.push_back(expression);
        }
        std::unordered_set<const ASTLambdaExpr*> lambdas;
        for (const auto* identity : summary.lambda_bodies) {
            const auto found = lambda_structure_index.find(identity);
            if (!identity || found == lambda_structure_index.end() || !lambdas.insert(identity).second) {
                error = "typed body seal found an invalid lambda discovery identity";
                return {};
            }
            const auto& structure = result->expression_structures[found->second];
            const auto use = expression_id(structure.expression);
            if (use == UINT32_MAX) {
                error = "typed body seal found a lambda without an expression identity"; return {};
            }
            result->discovery_lambdas.push_back({identity, structure.source_offset,
                use});
        }
        if (timing) timing->discovery_index_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - discovery_index_started).count();
        if (timing) timing->topology_finalize_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - topology_finalize_started).count();
        return result;
    }

    static std::shared_ptr<const CheckedTypedBody> seal_initializer(
        const ASTDecl* owner, const CheckedBodySummary& summary, std::string& error) {
        error.clear();
        if (!owner || owner->type != ASTDeclType::DECL_VARIABLE || summary.initializer_owner != owner ||
            !summary.execution_structure_validated || !summary.root_expression ||
            summary.root_expression_index >= summary.expression_order.size() ||
            summary.expression_order[summary.root_expression_index] != summary.root_expression) {
            error = "typed initializer seal requires a complete declaration and checked root";
            return {};
        }
        auto sealed = seal(nullptr, summary, summary.facts(), error, owner);
        if (!sealed) return {};
        if (summary.root_expression_index >= sealed->expression_order_indices.size()) {
            error = "typed initializer seal lacks its indexed root expression";
            return {};
        }
        const auto root = sealed->expression_order_indices[summary.root_expression_index];
        if (root == UINT32_MAX || root >= sealed->expressions.size()) {
            error = "typed initializer seal lacks its indexed root expression";
            return {};
        }
        // Publication is still private. This is the final indexed root before
        // the immutable body is handed to collection or deferred lowering.
        auto result = std::const_pointer_cast<CheckedTypedBody>(sealed);
        result->root_expression_index = root;
        return result;
    }
};
