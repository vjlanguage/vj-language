#pragma once

#include "vj/ast.hpp"
#include "vj/type_substitution_graph.hpp"
#include "vj/symbol_table.hpp"
#include <memory>
#include <mutex>
#include <span>
#include <unordered_map>
#include <vector>

namespace vj::engine::cpp {

// A compilation instance borrows immutable source facts and owns its binding
// vector. The destination context and admitted sources outlive this view.
// Discovery and CFG lowering must share this object, including its graph memo.
class CheckedInstanceTypeView final {
public:
    struct Argument { const Type* parameter; Type* value; };
    struct FunctionReference { const ASTDecl* declaration; uint32_t identity; const Type* signature; };
    CheckedInstanceTypeView() = default;
    explicit CheckedInstanceTypeView(TypeContext& context,
                                     std::span<const Argument> arguments = {})
        {
        parameters_.reserve(arguments.size());
        values_.reserve(arguments.size());
        for (const auto& argument : arguments) {
            parameters_.push_back(argument.parameter);
            values_.push_back(argument.value);
        }
        substitution_.parameter_variables = parameters_.data();
        substitution_.param_types = values_.data();
        substitution_.count = arguments.size();
        if (!arguments.empty())
            graph_ = std::make_unique<vj::semantic::TypeSubstitutionGraph>(context, substitution_);
    }
    CheckedInstanceTypeView(const CheckedInstanceTypeView&) = delete;
    CheckedInstanceTypeView& operator=(const CheckedInstanceTypeView&) = delete;

    [[nodiscard]] bool identity_view() const noexcept { return substitution_.count == 0; }

    const Type* resolve(const Type* source) {
        if (!source || failed_) return nullptr;
        // Nongeneric source owners already carry canonical checked types. Do
        // not route every summary root through the substitution memo table;
        // the table exists only for instantiated generic views.
        if (!substitution_.count) return source;
        const auto cached = resolved_types_.find(source);
        if (cached != resolved_types_.end()) return cached->second;
        if (snapshot_only_) {
            failed_ = true;
            return nullptr;
        }
        const auto* result = graph_->resolve(const_cast<Type*>(source));
        if (graph_->failed() || !result || result->kind == TypeKind::TYPE_ERROR) {
            failed_ = true;
            return nullptr;
        }
        resolved_types_.emplace(source, result);
        return result;
    }
    const Type* expression(const ASTExpr* source) {
        if (!source || failed()) return nullptr;
        const auto found = callable_uses_.find(source);
        if (found != callable_uses_.end()) return found->second;
        const Symbol* binding = nullptr;
        switch (source->type) {
            case ASTExprType::EXPR_IDENTIFIER: binding = source->as.identifier.checked_binding; break;
            case ASTExprType::EXPR_MEMBER: binding = source->as.member.checked_binding; break;
            case ASTExprType::EXPR_SCOPE_ACCESS: binding = source->as.scope.checked_binding; break;
            default: break;
        }
        if (binding && binding->type) return resolve(binding->type);
        return resolve(source->inferred_type);
    }
    const Type* binding(const Symbol* source) { return resolve(source ? source->type : nullptr); }

    // A callable's concrete type belongs to the checked use, not its shared
    // declaration symbol. Conflicting uses at one AST site reject publication.
    bool publish_callable_use(const ASTExpr* use, const Type* signature) {
        const auto* concrete = resolve(signature);
        if (!use || !concrete || concrete->kind != TypeKind::TYPE_FUNCTION) {
            failed_ = true;
            return false;
        }
        const auto [found, inserted] = callable_uses_.emplace(use, concrete);
        if (!inserted && !type_equal(found->second, concrete)) failed_ = true;
        return !failed_;
    }
    const Type* callable_use(const ASTExpr* use) const {
        if (failed()) return nullptr;
        const auto found = callable_uses_.find(use);
        return found == callable_uses_.end() ? nullptr : found->second;
    }
    bool failed() const noexcept { return failed_ || (graph_ && graph_->failed()); }
    bool publish_reference(const ASTExpr* use, FunctionReference reference) {
        if (failed() || !use || !reference.declaration || !reference.signature) return false;
        const auto [found, inserted] = references_.emplace(use, reference);
        if (!inserted && (found->second.declaration != reference.declaration ||
                          found->second.identity != reference.identity ||
                          !type_equal(found->second.signature, reference.signature))) failed_ = true;
        return !failed();
    }
    const FunctionReference* reference(const ASTExpr* use) const {
        if (failed()) return nullptr;
        const auto found = references_.find(use);
        return found == references_.end() ? nullptr : &found->second;
    }
    [[nodiscard]] const auto& resolved_types() const noexcept { return resolved_types_; }

    // Type substitution and checked-use memoization are populated during
    // discovery but may still be consulted by deferred lowering. A source
    // generation can share one instance view across body requests; serialize
    // the lowering transaction at that ownership boundary.
    [[nodiscard]] std::unique_lock<std::mutex> lock_lowering() const {
        return std::unique_lock<std::mutex>(lowering_mutex_);
    }

    // Freeze the checked facts needed by deferred lowering. The returned
    // object owns independent memo tables and has no substitution graph, so
    // lowering cannot mutate source-generation admission state.
    [[nodiscard]] std::shared_ptr<CheckedInstanceTypeView> lowering_snapshot() const {
        std::lock_guard guard(lowering_mutex_);
        if (!lowering_snapshot_) {
            auto snapshot = std::shared_ptr<CheckedInstanceTypeView>(new CheckedInstanceTypeView);
            snapshot->parameters_ = parameters_;
            snapshot->values_ = values_;
            snapshot->substitution_.parameter_variables = snapshot->parameters_.data();
            snapshot->substitution_.param_types = snapshot->values_.data();
            snapshot->substitution_.count = snapshot->values_.size();
            snapshot->resolved_types_ = resolved_types_;
            snapshot->callable_uses_ = callable_uses_;
            snapshot->references_ = references_;
            snapshot->failed_ = failed_;
            snapshot->snapshot_only_ = true;
            lowering_snapshot_ = std::move(snapshot);
        }
        return lowering_snapshot_;
    }

private:
    std::vector<const Type*> parameters_;
    std::vector<Type*> values_;
    TypeSubstitution substitution_{};
    std::unique_ptr<vj::semantic::TypeSubstitutionGraph> graph_;
    // Generic instantiation can ask for the same checked source type from
    // many expression facts. Keep the substitution graph out of that hot
    // loop; the view owns the memo for the lifetime of one instance.
    std::unordered_map<const Type*, const Type*> resolved_types_;
    std::unordered_map<const ASTExpr*, const Type*> callable_uses_;
    std::unordered_map<const ASTExpr*, FunctionReference> references_;
    bool failed_ = false;
    mutable std::mutex lowering_mutex_;
    mutable std::shared_ptr<CheckedInstanceTypeView> lowering_snapshot_;
    bool snapshot_only_ = false;
};

} // namespace vj::engine::cpp
