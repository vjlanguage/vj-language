#pragma once

#include "vj/checked_body_image_codec.hpp"
#include "vj/checked_typed_body.hpp"
#include "vj/checked_function_parameters.hpp"
#include <functional>

namespace vj::semantic::body_image {
// Publication callbacks resolve identities in the owning package catalogue.
// They must reject foreign pointers rather than assign guessed name identities.
// universe() is sampled after all rows have been published by the callbacks.
struct ReferencePublisher final {
    std::function<TypeRef(const Type*)> type;
    std::function<SymbolRef(const Symbol*)> symbol;
    std::function<DeclarationRef(const ASTDecl*)> declaration;
    std::function<DeclarationRef(const ASTFuncDecl*)> function;
    std::function<Universe()> universe;
};
struct BindingEnvironment final {
    DeclarationRef enclosing;
    std::vector<const Type*> parameters; // Complete outer-to-inner canonical list.
    std::uint32_t own_parameter_count = 0;
};
inline constexpr Schema source_schema{
    static_cast<std::uint32_t>(ASTExprType::EXPR_CAST),
    static_cast<std::uint32_t>(ASTStmtType::STMT_TRY),
    static_cast<std::uint32_t>(ASTPatternKind::PATTERN_GUARD),
    static_cast<std::uint32_t>(ASTDeclType::DECL_TYPE_ALIAS),
    static_cast<std::uint32_t>(ASTMemberOperation::ArrayAppend),
    static_cast<std::uint32_t>(ASTCheckedConversionKind::FlowNarrowing),
    static_cast<std::uint32_t>(ASTExprType::EXPR_LAMBDA),
    static_cast<std::uint32_t>(ASTExprType::EXPR_CALL)};

inline std::optional<Image> capture(const CheckedTypedBody& body, const ReferencePublisher& publisher,
                                    const BindingEnvironment& environment, std::string& error) {
    error.clear();
    auto fail = [&](const char* message) -> std::optional<Image> { error = message; return std::nullopt; };
    if (!publisher.type || !publisher.symbol || !publisher.declaration || !publisher.function || !publisher.universe)
        return fail("body capture requires complete reference publisher");
    if ((body.owner == nullptr) == (body.initializer_owner == nullptr) ||
        body.expressions.size() > max_items || body.statements.size() > max_items || body.patterns.size() > max_items ||
        environment.parameters.size() > max_items ||
        body.expressions.size() != body.expression_structure_indices.size() ||
        body.statements.size() != body.statement_structure_indices.size())
        return fail("body capture requires sealed indexed body");
    for (auto p : environment.parameters)
        if (!p || p->kind != TypeKind::TYPE_VAR || p->as.var.origin != p)
            return fail("body capture requires canonical binder environment");
    if (body.owner) {
        auto signature = body.function_entry.signature;
        if (body.function_entry.owner != body.owner || !signature || signature->kind != TypeKind::TYPE_FUNCTION ||
            !vj::semantic::function_parameter_variables_valid(signature->as.function) ||
            environment.own_parameter_count != signature->as.function.type_param_count ||
            environment.own_parameter_count > environment.parameters.size())
            return fail("body capture callable binder arity");
        const auto outer = environment.parameters.size() - environment.own_parameter_count;
        for (std::size_t i = 0; i < environment.own_parameter_count; ++i)
            if (environment.parameters[outer + i] != signature->as.function.type_param_variables[i])
                return fail("body capture callable binder identity");
    }
    bool resolved = true;
    auto type = [&](const Type* p) { auto r = p ? publisher.type(p) : TypeRef{}; resolved &= !p || !r.empty(); return r; };
    auto symbol = [&](const Symbol* p) { auto r = p ? publisher.symbol(p) : SymbolRef{}; resolved &= !p || !r.empty(); return r; };
    auto declaration = [&](const ASTDecl* p) { auto r = p ? publisher.declaration(p) : DeclarationRef{}; resolved &= !p || !r.empty(); return r; };
    auto formal = [&](const CheckedLambdaFormal& f) { return Formal{symbol(f.binding), type(f.type), symbol(f.alias)}; };
    Image result; auto& entry = result.entry;
    entry.enclosing = environment.enclosing; entry.own_parameter_count = environment.own_parameter_count;
    for (auto p : environment.parameters) entry.parameters.push_back(type(p));
    if (body.owner) {
        const auto& source = body.function_entry;
        entry.kind = named_function; entry.owner = publisher.function(body.owner);
        entry.signature = type(source.signature); entry.statement = {source.root_statement_index};
        entry.asynchronous = source.is_async; entry.variadic = source.is_variadic;
        entry.activity = source.is_activity; entry.published = source.published;
        for (const auto& f : source.formals) entry.formals.push_back(formal(f));
    } else {
        entry.kind = global_initializer; entry.owner = declaration(body.initializer_owner);
        entry.expression = {body.root_expression_index}; entry.published = true;
    }
    for (std::size_t i = 0; i < body.expressions.size(); ++i) {
        const auto index = body.expression_structure_indices[i];
        if (index >= body.expression_structures.size()) return fail("body capture expression structure index");
        const auto& f = body.expressions[i]; const auto& s = body.expression_structures[index];
        if (f.kind != s.kind || f.type != s.checked_type)
            return fail("body capture mismatched expression facts");
        Expression e;
        e.kind = static_cast<std::uint32_t>(f.kind); e.type = type(f.type);
        e.fact_binding = symbol(f.binding); e.fact_call_target = symbol(f.call_target); e.fact_call_signature = type(f.call_signature);
        e.source_offset = s.source_offset; e.operation = static_cast<std::uint32_t>(s.operation);
        e.member_operation = static_cast<std::uint32_t>(s.member_operation); e.binding = symbol(s.binding);
        e.reference_declaration = declaration(s.reference_declaration); e.reference_signature = type(s.reference_signature);
        e.reference_identity = s.reference_identity; e.has_reference = s.has_reference;
        e.call_target = symbol(s.call_target); e.call_variant = symbol(s.call_variant); e.call_signature = type(s.call_signature);
        for (auto p : s.call_instantiation.own_arguments) e.instantiation.arguments.push_back(type(p));
        for (auto r : s.call_instantiation.receiver_arguments) e.instantiation.receivers.push_back({type(r.parameter), type(r.value)});
        e.instantiation.published = s.call_instantiation.published;
        e.receiver_parameter_count = s.call_receiver_parameter_count; e.argument_count = s.call_argument_count;
        e.checked_argument_count = s.call_checked_argument_count;
        e.has_type_arguments = s.call_has_type_arguments; e.has_workflow_input = s.call_has_workflow_input;
        e.has_callee_operand = s.call_has_callee_operand; e.unary_prefix = s.unary_prefix;
        e.lambda_parameter_count = s.lambda_parameter_count; e.conversions_complete = s.conversion_chain_complete;
        e.storage_conversions_complete = s.storage_conversion_chain_complete;
        auto conversions = [&](const auto& records, auto& output) {
            for (const auto& c : records) output.push_back({static_cast<std::uint32_t>(c.kind), type(c.source_type), type(c.target_type), symbol(c.storage_binding)});
        };
        conversions(s.conversions, e.conversions); conversions(s.storage_conversions, e.storage_conversions);
        for (const auto& c : s.captures) e.captures.push_back({symbol(c.binding), c.is_mutable});
        for (const auto& fml : s.lambda_formals) e.lambda_formals.push_back(formal(fml));
        e.lambda_expression = {s.lambda_body_expression_index}; e.lambda_statement = {s.lambda_body_statement_index};
        e.lambda_is_expression = s.lambda_is_expression;
        e.lambda_asynchronous = s.lambda_asynchronous;
        for (auto id : s.operand_expression_indices) e.operands.push_back({id});
        for (auto id : s.checked_argument_expression_indices) e.checked_arguments.push_back({id});
        for (const auto& arm : s.match_arms) {
            e.match_patterns.push_back({arm.pattern_index});
            e.match_values.push_back({arm.value_index});
            e.match_bodies.push_back({arm.body_index});
            e.match_is_block.push_back(arm.is_block);
        }
        e.field_names = s.field_names; e.field_is_spread = s.field_is_spread;
        e.operand_is_spread = s.operand_is_spread; e.borrowable_access_chain = s.borrowable_access_chain;
        e.borrowable_access_chain_complete = s.borrowable_access_chain_complete;
        e.integer_value = s.integer_value; e.float_bits = std::bit_cast<std::uint64_t>(s.float_value);
        e.bool_value = s.bool_value; e.string_value = s.string_value; e.member_name = s.member_name;
        e.has_literal_value = s.has_literal_value;
        e.template_parts = s.template_parts; e.template_part_is_expression = s.template_part_is_expression;
        e.template_is_backtick = s.template_is_backtick;
        e.assignment_pattern = {s.assignment_pattern_index};
        result.expressions.push_back(std::move(e));
    }
    for (std::size_t i = 0; i < body.statements.size(); ++i) {
        auto index = body.statement_structure_indices[i];
        if (index >= body.statement_structures.size()) return fail("body capture statement structure index");
        const auto& f = body.statements[i]; const auto& s = body.statement_structures[index];
        if (f.kind != s.kind) return fail("body capture mismatched statement facts");
        Statement out; out.kind = static_cast<std::uint32_t>(f.kind); out.ordinal = f.ordinal;
        out.parent = {f.parent_index};
        out.primary = {s.primary_expression_index}; out.secondary = {s.secondary_expression_index}; out.tertiary = {s.tertiary_expression_index};
        out.declaration = declaration(s.declaration); out.declaration_kind = static_cast<std::uint32_t>(s.declaration_kind);
        out.declaration_binding = symbol(s.declaration_binding); out.declaration_type = type(s.declaration_type);
        out.initializer = {s.declaration_initializer_expression_index}; out.mutable_declaration = s.declaration_is_mutable;
        out.workflow_input = s.declaration_is_workflow_input; out.pattern = {s.pattern_index};
        out.conditional_binding = symbol(s.conditional_binding); out.has_conditional_binding = s.conditional_has_binding;
        out.range_inclusive = s.range_inclusive; out.explicit_range = s.range_is_explicit;
        out.range_start = {s.range_start_expression_index}; out.range_end = {s.range_end_expression_index};
        out.workflow_output = s.return_is_workflow_output; out.workflow_publish = s.return_is_workflow_publish;
        out.workflow_artifact = s.return_is_workflow_artifact;
        for (auto child : s.child_statement_indices) out.children.push_back({child});
        result.statements.push_back(std::move(out));
        if (s.kind == ASTStmtType::STMT_TRY) {
            Try region{{static_cast<std::uint32_t>(i)}, type(s.failure_diagnostic_type), s.has_finally, {}};
            for (const auto& clause : s.catch_clauses)
                region.clauses.push_back({symbol(clause.binding), type(clause.type), clause.native_type});
            result.try_regions.push_back(std::move(region));
        }
    }
    for (const auto& region : body.cleanup_regions) {
        if (region.statement_index >= result.statements.size() ||
            region.body_statement_index >= result.statements.size() ||
            (region.parent_statement_index != UINT32_MAX &&
             region.parent_statement_index >= result.statements.size()))
            return fail("body capture cleanup region statement index");
        CleanupRegion out;
        out.statement = {region.statement_index};
        out.body = {region.body_statement_index};
        if (region.parent_statement_index != UINT32_MAX)
            out.parent = {region.parent_statement_index};
        result.cleanup_regions.push_back(out);
    }
    for (const auto& p : body.patterns) {
        Pattern out; out.kind = static_cast<std::uint32_t>(p.kind); out.type = type(p.type); out.binding = symbol(p.binding);
        out.variant = symbol(p.variant); out.variant_is_type = p.variant_is_type_pattern; out.inner = {p.variant_inner_index};
        out.inner_kind = static_cast<std::uint32_t>(p.variant_inner_kind); out.inner_has_rest = p.variant_inner_has_rest;
        for (auto id : p.variant_element_indices) out.elements.push_back({id});
        for (auto id : p.variant_field_pattern_indices) out.field_patterns.push_back({id});
        out.field_names = p.variant_field_names; result.patterns.push_back(std::move(out));
    }
    for (auto id : body.expression_order_indices) result.expression_order.push_back({id});
    for (auto p : body.discovery_roots) result.discovery_roots.push_back(type(p));
    for (auto p : body.discovery_bindings) result.discovery_bindings.push_back(symbol(p));
    for (const auto& [id, signature] : body.host_signatures) result.hosts.push_back({id, type(signature)});
    std::sort(result.hosts.begin(), result.hosts.end(), [](const auto& a, const auto& b) { return a.identity < b.identity; });
    for (auto id : body.callable_expression_indices) result.callable_uses.push_back({id});
    for (const auto& lambda : body.discovery_lambdas)
        result.lambdas.push_back({{lambda.expression_index}, lambda.source_offset});
    result.universe = publisher.universe();
    if (!resolved) return fail("body capture unresolved package reference");
    if (!validate(result, source_schema, error)) return std::nullopt;
    return result;
}
} // namespace vj::semantic::body_image
