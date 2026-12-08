#pragma once

#include "vj/checked_callable_declaration.hpp"
#include "vj/checked_body_image_capture.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/checked_enum_binding.hpp"
#include "vj/checked_package_reference_scope.hpp"
#include <chrono>

namespace vj::engine::cpp {

struct CheckedBodyMaterializationTiming final {
    double admission_ms = 0.0;
    double validation_ms = 0.0;
    double construction_ms = 0.0;
};

// One projection per admitted store and compilation owner. Bodies share this
// immutable metadata instead of copying the entire symbol catalogue per body.
class CheckedPackageBodyBindings;
inline std::shared_ptr<const CheckedTypedBody> materialize_checked_package_body(
    const Symbol&, std::shared_ptr<const CheckedPackageBodyBindings>&, std::string&,
    std::shared_ptr<const CheckedPackageReferenceScope> = {},
    CheckedBodyMaterializationTiming* = nullptr);

class CheckedPackageBodyBindings final {
    friend std::shared_ptr<const CheckedTypedBody> materialize_checked_package_body(
        const Symbol&, std::shared_ptr<const CheckedPackageBodyBindings>&, std::string&,
        std::shared_ptr<const CheckedPackageReferenceScope>, CheckedBodyMaterializationTiming*);
    CheckedPackageBodyBindings() = default;
    const vj::semantic::SemanticBodyStore* store = nullptr;
    std::shared_ptr<const CheckedPackageReferenceScope> scope;
    std::vector<vj::semantic::body_image::SymbolRow> rows;
    std::vector<Symbol> symbols;
    std::vector<const Symbol*> bindings;
    std::vector<const ASTDecl*> declarations;
    // Body ownership is authenticated once per admitted store so each body
    // materialization can resolve its image in O(1) time.
    std::vector<const vj::semantic::body_image::Image*> bodies_by_owner;
public:
    ~CheckedPackageBodyBindings() = default;
    CheckedPackageBodyBindings(const CheckedPackageBodyBindings&) = delete;
    CheckedPackageBodyBindings& operator=(const CheckedPackageBodyBindings&) = delete;
    CheckedPackageBodyBindings(CheckedPackageBodyBindings&&) = delete;
    CheckedPackageBodyBindings& operator=(CheckedPackageBodyBindings&&) = delete;
};

// This is a package producer for the existing indexed compiler input, not an
// executable admission boundary. The ordinary collector and lowerer still own
// instance references, type substitution, CFG checks and runtime publication.
inline std::shared_ptr<const CheckedTypedBody> materialize_checked_package_body(
    const Symbol& definition, std::shared_ptr<const CheckedPackageBodyBindings>& metadata_cache, std::string& error,
    std::shared_ptr<const CheckedPackageReferenceScope> scope, CheckedBodyMaterializationTiming* timing) {
    using namespace vj::semantic::body_image;
    error.clear();
    const auto fail = [&](const char* message) -> std::shared_ptr<const CheckedTypedBody> {
        error = message; return {};
    };
    const auto* module = definition.definition_owner;
    const auto* store = module ? module->checked_body_store : nullptr;
    if (!store || !definition.declaration) return fail("package body lacks its retained declaration store");
    const auto membership = store->declarations.find(definition.declaration);
    if (membership == store->declarations.end() || membership->second.empty() ||
        membership->second.value > store->catalogue.declarations.size())
        return fail("package body lacks exact declaration membership");
    const auto admission_started = std::chrono::steady_clock::now();
    const auto admitted = CheckedCallableDeclaration::admit(definition, nullptr, error);
    if (timing) timing->admission_ms += std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - admission_started).count();
    if (!admitted) return {};
    const auto definition_symbol = store->symbols.find(&definition);
    if (definition_symbol == store->symbols.end() ||
        store->catalogue.symbols[definition_symbol->second.value-1].host_identity)
        return fail("package body host symbol lacks authenticated compiler binding");
    const auto& declaration = store->catalogue.declarations[membership->second.value-1];
    const Image* image = nullptr;
    if (metadata_cache && membership->second.value < metadata_cache->bodies_by_owner.size()) {
        image = metadata_cache->bodies_by_owner[membership->second.value];
    } else {
        // The first materialization builds the authenticated index below; use
        // the original exact-owner scan only for that bootstrap call.
        for (const auto& candidate : store->catalogue.bodies) {
            if (candidate.entry.owner != membership->second) continue;
            if (image) return fail("package body repeats its checked declaration");
            image = &candidate;
        }
    }
    if (!image || image->universe != store->catalogue.universe ||
        image->entry.kind != named_function || image->entry.signature != declaration.signature ||
        image->entry.enclosing != declaration.enclosing || image->entry.parameters != declaration.parameters ||
        image->entry.own_parameter_count != declaration.own_parameter_count)
        return fail("package body entry disagrees with its admitted declaration");
    const auto validation_started = std::chrono::steady_clock::now();
    if (!validate(*image, source_schema, error)) return {};
    if (timing) timing->validation_ms += std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - validation_started).count();

    if (metadata_cache && (metadata_cache->store != store || metadata_cache->scope != scope))
        return fail("package body metadata belongs to another admitted store or compiler scope");
    bool resolved = true;
    const auto type = [&](TypeRef ref) -> const Type* {
        if (ref.empty()) return nullptr;
        if (ref.value > store->bindings->types.size() || !store->bindings->types[ref.value-1]) {
            resolved = false; return nullptr;
        }
        return store->bindings->types[ref.value-1];
    };
    if (!metadata_cache) {
        auto metadata = std::shared_ptr<CheckedPackageBodyBindings>(new CheckedPackageBodyBindings);
        metadata->store = store;
        metadata->scope = scope;
        metadata->rows = store->catalogue.symbols;
        metadata->symbols.resize(metadata->rows.size());
        metadata->bindings.resize(metadata->rows.size());
        metadata->declarations.resize(store->catalogue.declarations.size());
        metadata->bodies_by_owner.resize(store->catalogue.declarations.size() + 1);
        for (const auto& candidate : store->catalogue.bodies) {
            const auto owner = candidate.entry.owner.value;
            if (candidate.entry.owner.empty() || owner >= metadata->bodies_by_owner.size())
                return fail("package body image owner is outside its admitted declaration catalogue");
            if (metadata->bodies_by_owner[owner])
                return fail("package body repeats its checked declaration");
            metadata->bodies_by_owner[owner] = &candidate;
        }
        auto& declarations = metadata->declarations;
        for (const auto& [pointer, ref] : store->declarations) {
            if (!pointer || ref.empty() || ref.value > declarations.size())
                return fail("package body declaration metadata index is invalid");
            if (declarations[ref.value-1] && declarations[ref.value-1] != pointer)
                return fail("package body declaration metadata is ambiguous");
            declarations[ref.value-1] = pointer;
        }
        for (const auto& [pointer, ref] : store->symbols) {
            if (!pointer || ref.empty() || ref.value > metadata->bindings.size())
                return fail("package body symbol metadata index is invalid");
            if (metadata->bindings[ref.value-1] && metadata->bindings[ref.value-1] != pointer)
                return fail("package body symbol metadata is ambiguous");
            metadata->bindings[ref.value-1] = pointer;
        }
        for (std::size_t i = 0; i < metadata->rows.size(); ++i) {
            const auto& row = metadata->rows[i];
            // A serialized ID is not a compiler-published host capability.
            // Referenced hosts resolve through the compiler-published scope below.
            // Unused catalogue rows cannot grant host authority or prevent an
            // unrelated pure body from entering the common compiler input.
            // A referenced unbound host is rejected by symbol() below.
            if (row.host_identity) { metadata->bindings[i] = nullptr; continue; }
            if (metadata->bindings[i]) {
                if (metadata->bindings[i]->type != type(row.type) ||
                    static_cast<std::uint32_t>(metadata->bindings[i]->kind) != row.kind ||
                    metadata->bindings[i]->compiler_host_identity ||
                    metadata->bindings[i]->enum_discriminant != row.enum_discriminant)
                    return fail("package body symbol metadata disagrees with its admitted row");
                continue;
            }
            if (!row.declaration.empty() && row.declaration.value <= store->catalogue.declarations.size()) {
                const auto& declared=store->catalogue.declarations[row.declaration.value-1];
                const auto path=store->bindings->module_paths.find(declared.module);
                if (path==store->bindings->module_paths.end()) return fail("package body reference lacks its module path");
                if (module->resolved_path && path->second!=module->resolved_path &&
                    (row.kind==SYMBOL_FUNCTION || row.kind==SYMBOL_VARIABLE || row.kind==SYMBOL_CONSTANT)) {
                    const auto* canonical=scope?scope->resolve(*store,row,error):nullptr;
                    if (!error.empty()) return {};
                    metadata->bindings[i]=canonical;
                    if (canonical) declarations[row.declaration.value-1]=canonical->declaration;
                    continue;
                }
            }
            auto& symbol = metadata->symbols[i];
            symbol.name = row.name.c_str(); symbol.link_name = row.link_name.c_str();
            symbol.kind = static_cast<SymbolKind>(row.kind); symbol.flags = row.flags;
            symbol.function_effects = row.effects; symbol.compiler_host_identity = row.host_identity;
            symbol.type = const_cast<Type*>(type(row.type));
            symbol.visibility = static_cast<Visibility>(row.visibility);
            symbol.overload_index = row.overload_index; symbol.enum_discriminant = row.enum_discriminant;
            if (row.source_offset > UINT32_MAX) return fail("package body symbol source offset exceeds its metadata domain");
            symbol.location.offset = static_cast<std::uint32_t>(row.source_offset);
            if (!row.declaration.empty()) {
                if (row.declaration.value > declarations.size()) return fail("package body symbol declaration is invalid");
                symbol.declaration = const_cast<ASTDecl*>(declarations[row.declaration.value-1]);
            }
            if (!bind_checked_enum_symbol(symbol, error)) return {};
            metadata->bindings[i] = &symbol;
        }
        if (!resolved) return fail("package body metadata has an unresolved type reference");
        metadata_cache = std::move(metadata);
    }
    const auto& metadata = metadata_cache;
    const auto& declarations = metadata->declarations;
    std::unordered_set<const Type*> seen_host_roots;
    std::vector<const Type*> host_roots;
    const auto symbol = [&](SymbolRef ref) -> const Symbol* {
        if (ref.empty()) return nullptr;
        if (ref.value<=metadata->rows.size() && metadata->rows[ref.value-1].host_identity) {
            const auto* host=scope?scope->resolve_host(*store,metadata->rows[ref.value-1],error,&definition):nullptr;
            if (!host) resolved=false;
            else if (seen_host_roots.insert(host->type).second) host_roots.push_back(host->type);
            return host;
        }
        if (ref.value > metadata->bindings.size() || !metadata->bindings[ref.value-1]) {
            resolved = false; return nullptr;
        }
        return metadata->bindings[ref.value-1];
    };
    const auto provenance = [&](DeclarationRef ref) -> const ASTDecl* {
        if (ref.empty()) return nullptr;
        if (ref.value > declarations.size()) { resolved = false; return nullptr; }
        return declarations[ref.value-1];
    };
    const auto formal = [&](const Formal& f) {
        return CheckedLambdaFormal{symbol(f.binding), type(f.type), symbol(f.alias)};
    };
    const auto construction_started = std::chrono::steady_clock::now();
    auto body = std::make_shared<CheckedTypedBody>();
    body->metadata_owner = metadata;
    body->owner = &definition.declaration->as.func;
    auto& entry = body->function_entry;
    // The authenticated image already contains exact cardinalities. Reserve
    // the immutable checked-body vectors before reconstruction so source-cold
    // lowering does not repeatedly grow them while copying an admitted body.
    // This is allocation-only: image order, identities, and all validation
    // boundaries remain unchanged.
    entry.formals.reserve(image->entry.formals.size());
    body->expressions.reserve(image->expressions.size());
    body->expression_structures.reserve(image->expressions.size());
    body->expression_structure_indices.reserve(image->expressions.size());
    body->statements.reserve(image->statements.size());
    body->statement_structures.reserve(image->statements.size());
    body->statement_structure_indices.reserve(image->statements.size());
    body->patterns.reserve(image->patterns.size());
    body->expression_order_indices.reserve(image->expression_order.size());
    body->discovery_roots.reserve(image->discovery_roots.size() + image->hosts.size());
    body->discovery_bindings.reserve(image->discovery_bindings.size());
    entry.owner = body->owner; entry.signature = admitted->signature();
    entry.root_statement_index = image->entry.statement.value;
    entry.is_async = image->entry.asynchronous; entry.is_variadic = image->entry.variadic;
    entry.is_activity = image->entry.activity; entry.published = image->entry.published;
    for (const auto& f : image->entry.formals) entry.formals.push_back(formal(f));

    const auto indices = [](const auto& refs, auto& output) {
        output.reserve(refs.size()); for (const auto ref : refs) output.push_back(ref.value);
    };
    for (const auto& e : image->expressions) {
        body->expressions.push_back({nullptr, static_cast<ASTExprType>(e.kind), type(e.type),
            symbol(e.fact_binding), symbol(e.fact_call_target), type(e.fact_call_signature)});
        CheckedExpressionStructure s;
        s.kind = static_cast<ASTExprType>(e.kind); s.checked_type = type(e.type);
        s.source_offset = e.source_offset; s.operation = static_cast<ASTTokenKind>(e.operation);
        s.member_operation = static_cast<ASTMemberOperation>(e.member_operation); s.binding = symbol(e.binding);
        s.reference_declaration = provenance(e.reference_declaration); s.reference_signature = type(e.reference_signature);
        s.reference_identity = e.reference_identity; s.has_reference = e.has_reference;
        if (s.has_reference && !s.reference_declaration) return fail("package body callable reference lacks admitted declaration metadata");
        s.call_target = symbol(e.call_target); s.call_variant = symbol(e.call_variant); s.call_signature = type(e.call_signature);
        for (const auto ref : e.instantiation.arguments) s.call_instantiation.own_arguments.push_back(type(ref));
        for (const auto& ref : e.instantiation.receivers)
            s.call_instantiation.receiver_arguments.push_back({type(ref.parameter), type(ref.value)});
        s.call_instantiation.published = e.instantiation.published;
        s.call_receiver_parameter_count = e.receiver_parameter_count; s.call_argument_count = e.argument_count;
        s.call_checked_argument_count = e.checked_argument_count;
        s.call_has_type_arguments = e.has_type_arguments; s.call_has_workflow_input = e.has_workflow_input;
        s.call_has_callee_operand = e.has_callee_operand; s.unary_prefix = e.unary_prefix;
        s.lambda_parameter_count = e.lambda_parameter_count; s.conversion_chain_complete = e.conversions_complete;
        s.storage_conversion_chain_complete = e.storage_conversions_complete;
        const auto conversions = [&](const auto& input, auto& output) {
            for (const auto& c : input) output.push_back({static_cast<ASTCheckedConversionKind>(c.kind),
                type(c.source), type(c.target), symbol(c.storage)});
        };
        conversions(e.conversions, s.conversions); conversions(e.storage_conversions, s.storage_conversions);
        for (const auto& c : e.captures) s.captures.push_back({symbol(c.binding), c.mutable_binding});
        for (const auto& f : e.lambda_formals) s.lambda_formals.push_back(formal(f));
        s.lambda_body_expression_index = e.lambda_expression.value; s.lambda_body_statement_index = e.lambda_statement.value;
        s.lambda_is_expression = e.lambda_is_expression;
        s.lambda_asynchronous = e.lambda_asynchronous;
        indices(e.operands, s.operand_expression_indices); indices(e.checked_arguments, s.checked_argument_expression_indices);
        s.match_arms.reserve(e.match_patterns.size());
        for (std::size_t i = 0; i < e.match_patterns.size(); ++i) {
            s.match_arms.push_back({nullptr, nullptr, nullptr, e.match_is_block[i],
                e.match_patterns[i].value, e.match_values[i].value, e.match_bodies[i].value});
        }
        s.field_names = e.field_names; s.field_is_spread = e.field_is_spread; s.operand_is_spread = e.operand_is_spread;
        s.borrowable_access_chain = e.borrowable_access_chain; s.borrowable_access_chain_complete = e.borrowable_access_chain_complete;
        s.integer_value = e.integer_value; s.float_value = std::bit_cast<double>(e.float_bits);
        s.bool_value = e.bool_value; s.string_value = e.string_value; s.member_name = e.member_name;
        s.has_literal_value = e.has_literal_value;
        s.template_parts = e.template_parts; s.template_part_is_expression = e.template_part_is_expression;
        s.template_is_backtick = e.template_is_backtick;
        s.assignment_pattern_index = e.assignment_pattern.value;
        body->expression_structure_indices.push_back(static_cast<std::uint32_t>(body->expression_structures.size()));
        body->expression_structures.push_back(std::move(s));
    }
    for (const auto& s : image->statements) {
        body->statements.push_back({nullptr, nullptr, static_cast<ASTStmtType>(s.kind), s.ordinal, s.parent.value});
        CheckedStatementStructure out; out.kind = static_cast<ASTStmtType>(s.kind);
        out.primary_expression_index = s.primary.value; out.secondary_expression_index = s.secondary.value;
        out.tertiary_expression_index = s.tertiary.value; out.declaration = provenance(s.declaration);
        out.declaration_kind = static_cast<ASTDeclType>(s.declaration_kind); out.declaration_binding = symbol(s.declaration_binding);
        out.declaration_type = type(s.declaration_type); out.declaration_initializer_expression_index = s.initializer.value;
        out.declaration_is_mutable = s.mutable_declaration; out.declaration_is_workflow_input = s.workflow_input;
        out.pattern_index = s.pattern.value; out.conditional_binding = symbol(s.conditional_binding);
        out.conditional_has_binding = s.has_conditional_binding; out.range_inclusive = s.range_inclusive;
        out.range_is_explicit = s.explicit_range; out.range_start_expression_index = s.range_start.value;
        out.range_end_expression_index = s.range_end.value; out.return_is_workflow_output = s.workflow_output;
        out.return_is_workflow_publish = s.workflow_publish; out.return_is_workflow_artifact = s.workflow_artifact;
        indices(s.children, out.child_statement_indices);
        body->statement_structure_indices.push_back(static_cast<std::uint32_t>(body->statement_structures.size()));
        body->statement_structures.push_back(std::move(out));
    }
    for (const auto& p : image->patterns) {
        CheckedTypedBody::Pattern out; out.kind = static_cast<ASTPatternKind>(p.kind);
        out.type = type(p.type); out.binding = symbol(p.binding); out.variant = symbol(p.variant);
        out.variant_is_type_pattern = p.variant_is_type; out.variant_inner_index = p.inner.value;
        out.variant_inner_kind = static_cast<ASTPatternKind>(p.inner_kind); out.variant_inner_has_rest = p.inner_has_rest;
        indices(p.elements, out.variant_element_indices); indices(p.field_patterns, out.variant_field_pattern_indices);
        out.variant_field_names = p.field_names; body->patterns.push_back(std::move(out));
    }
    for (const auto& region : image->try_regions) {
        auto& structure = body->statement_structures[region.statement.value];
        if (structure.kind != ASTStmtType::STMT_TRY) return fail("package try region has a different statement owner");
        structure.failure_diagnostic_type = type(region.diagnostic_type);
        structure.has_finally = region.has_finally;
        for (const auto& clause : region.clauses)
            structure.catch_clauses.push_back({symbol(clause.binding), type(clause.type), clause.native_type});
    }
    indices(image->expression_order, body->expression_order_indices);
    for (const auto ref : image->discovery_roots) body->discovery_roots.push_back(type(ref));
    for (const auto ref : image->discovery_bindings) body->discovery_bindings.push_back(symbol(ref));
    for (const auto* root : host_roots) body->discovery_roots.push_back(root);
    for (const auto& host : image->hosts) {
        const auto* signature = type(host.signature);
        if (!vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(host.identity)) ||
            !signature || signature->kind != TypeKind::TYPE_FUNCTION ||
            !body->host_signatures.emplace(host.identity, signature).second)
            return fail("package body host signature lacks its compiler contract");
    }
    indices(image->callable_uses, body->callable_expression_indices);
    for (const auto& lambda : image->lambdas)
        body->discovery_lambdas.push_back({nullptr, lambda.source_offset, lambda.expression.value});
    if (!resolved) return fail("package body has an unresolved admitted reference");
    if (timing) timing->construction_ms += std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - construction_started).count();
    return body;
}
} // namespace vj::engine::cpp
