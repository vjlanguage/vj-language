#pragma once

#include "vj/checked_compilation_graph.hpp"
#include "vj/checked_function_parameters.hpp"
#include "vj/semantic_body_store.hpp"

namespace vj::engine::cpp {

// Declaration admission is deliberately weaker than executable admission. This
// record owns binder order, but borrows the existing checked generation's types.
class CheckedCallableDeclaration final {
    const Type* signature_ = nullptr;
    std::vector<const Type*> parameters_;
    std::size_t own_count_ = 0;

    CheckedCallableDeclaration() = default;
    bool validate(std::string& error) const {
        const auto fail = [&](const char* message) { error = message; return false; };
        if (!signature_ || signature_->kind != TypeKind::TYPE_FUNCTION ||
            own_count_ != signature_->as.function.type_param_count || own_count_ > parameters_.size() ||
            !vj::semantic::function_parameter_variables_valid(signature_->as.function))
            return fail("callable declaration lacks a canonical checked signature");
        std::unordered_set<const Type*> unique;
        for (const auto* variable : parameters_)
            if (!variable || variable->kind != TypeKind::TYPE_VAR || variable->as.var.origin != variable ||
                !unique.insert(variable).second)
                return fail("callable declaration lacks unique canonical parameter identities");
        const auto outer = parameters_.size() - own_count_;
        for (std::size_t i = 0; i < own_count_; ++i)
            if (parameters_[outer+i] != signature_->as.function.type_param_variables[i])
                return fail("callable declaration own binder order disagrees with its signature");
        return true;
    }

public:
    [[nodiscard]] const Type* signature() const noexcept { return signature_; }
    [[nodiscard]] std::span<const Type* const> parameters() const noexcept { return parameters_; }
    [[nodiscard]] std::size_t own_count() const noexcept { return own_count_; }

    [[nodiscard]] static std::optional<CheckedCallableDeclaration> admit(
        const Symbol& definition, const vj::semantic::CheckedCompilationGraph* graph, std::string& error) {
        error.clear();
        const auto fail = [&](const char* message) -> std::optional<CheckedCallableDeclaration> {
            error = message; return {};
        };
        if (definition.kind != SYMBOL_FUNCTION || !definition.declaration ||
            definition.declaration->type != ASTDeclType::DECL_FUNCTION || !definition.type ||
            definition.type->kind != TypeKind::TYPE_FUNCTION)
            return fail("callable declaration requires a checked function binding");
        CheckedCallableDeclaration result;
        result.signature_ = definition.type;
        const auto* module = definition.definition_owner;
        const auto* store = module ? module->checked_body_store : nullptr;
        if (store) {
            // The reader publishes these exact memberships only after admitting
            // the ordinary package's catalogue and its common type table.
            const auto symbol = store->symbols.find(&definition);
            const auto declaration = store->declarations.find(definition.declaration);
            if (symbol == store->symbols.end() || declaration == store->declarations.end() ||
                symbol->second.empty() || symbol->second.value > store->catalogue.symbols.size() ||
                declaration->second.empty() || declaration->second.value > store->catalogue.declarations.size() ||
                !store->bindings || store->bindings->types.size() != store->catalogue.universe.types)
                return fail("callable declaration lacks authenticated package membership");
            const auto& s = store->catalogue.symbols[symbol->second.value-1];
            const auto& d = store->catalogue.declarations[declaration->second.value-1];
            const auto type = [&](vj::semantic::body_image::TypeRef ref) -> const Type* {
                return ref.empty() || ref.value > store->bindings->types.size()
                    ? nullptr : store->bindings->types[ref.value-1];
            };
            if (s.kind != SYMBOL_FUNCTION || s.declaration != declaration->second ||
                d.kind != static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION) ||
                s.type != d.signature || type(d.signature) != definition.type)
                return fail("callable declaration package signature or owner mismatch");
            result.own_count_ = d.own_parameter_count;
            for (const auto ref : d.parameters) result.parameters_.push_back(type(ref));
        } else {
            const auto* owner = graph ? graph->declaration_owner(definition.declaration) : nullptr;
            const auto* record = owner ? owner->declarations.find(definition.declaration) : nullptr;
            const auto& function = definition.declaration->as.func;
            const bool concrete_external = module_is_authenticated_executable_owner(module);
            if (concrete_external && function.type_param_count)
                return fail("installed aggregate function unexpectedly has generic parameters");
            if (!concrete_external &&
                (!record || !record->signature_resolved || !record->body_checked))
                return fail("execution instance definition lacks an admitted checked owner");
            if (record) {
                const auto* canonical = record->symbol ? record->symbol->type : nullptr;
                if (!canonical || canonical->kind != TypeKind::TYPE_FUNCTION ||
                    !type_equal(definition.type, canonical) ||
                    !vj::semantic::function_parameter_variables_valid(canonical->as.function) ||
                    !vj::semantic::function_parameter_variables_valid(definition.type->as.function) ||
                    canonical->as.function.type_param_count != definition.type->as.function.type_param_count)
                    return fail("callable declaration source signature disagrees with its checked owner");
                for (std::size_t i = 0; i < canonical->as.function.type_param_count; ++i)
                    if (canonical->as.function.type_param_variables[i] != definition.type->as.function.type_param_variables[i])
                        return fail("callable declaration source binder disagrees with its checked owner");
            }
            const auto append = [&](const ASTTypeParam* parameters, std::size_t count) {
                if (count && (!owner || !parameters)) return false;
                for (std::size_t i = 0; i < count; ++i)
                    result.parameters_.push_back(owner->declarations.parameter_variable(&parameters[i]));
                return true;
            };
            if (record && record->enclosing_declaration) {
                const auto& parent = *record->enclosing_declaration;
                if (parent.type == ASTDeclType::DECL_IMPL) {
                    if (!append(parent.as.impl.type_params, parent.as.impl.type_param_count))
                        return fail("execution instance parameter owner is missing");
                } else if (parent.type == ASTDeclType::DECL_STRUCT) {
                    if (!append(parent.as.struct_decl.type_params, parent.as.struct_decl.type_param_count))
                        return fail("execution instance parameter owner is missing");
                } else return fail("execution instance enclosing parameter owner is unsupported");
            }
            result.own_count_ = function.type_param_count;
            const auto& signature = definition.type->as.function;
            if (result.own_count_ != signature.type_param_count ||
                !vj::semantic::function_parameter_variables_valid(signature))
                return fail("execution instance signature lacks canonical parameter identities");
            for (std::size_t i = 0; i < result.own_count_; ++i)
                result.parameters_.push_back(signature.type_param_variables[i]);
        }
        if (!result.validate(error)) return {};
        return result;
    }
};
} // namespace vj::engine::cpp
