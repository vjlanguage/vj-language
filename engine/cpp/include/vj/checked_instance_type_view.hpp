#pragma once

#include "vj/ast.hpp"
#include "vj/checked_typed_body.hpp"
#include "vj/type_substitution_graph.hpp"
#include "vj/symbol_table.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <memory>
#include <functional>
#include <optional>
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
    using TypeMap = std::unordered_map<const Type*, const Type*, std::hash<const Type*>,
        std::equal_to<const Type*>, ComponentCandidateAllocator<std::pair<const Type* const, const Type*>>>;
    using ReferenceMap = std::unordered_map<std::uint32_t, FunctionReference, std::hash<std::uint32_t>,
        std::equal_to<std::uint32_t>, ComponentCandidateAllocator<std::pair<const std::uint32_t, FunctionReference>>>;
    CheckedInstanceTypeView() = default;
    explicit CheckedInstanceTypeView(const std::shared_ptr<ComponentCandidateMemory>& memory)
        : parameters_(ComponentCandidateAllocator<const Type*>{memory}),
          values_(ComponentCandidateAllocator<Type*>{memory}),
          resolved_types_(0, std::hash<const Type*>{}, std::equal_to<const Type*>{},
              TypeMap::allocator_type{memory}),
          references_(0, std::hash<std::uint32_t>{}, std::equal_to<std::uint32_t>{},
              ReferenceMap::allocator_type{memory}) {}
    // Arguments must be concrete checked execution types. The instance owner
    // authenticates them with CheckedTypeGraph::capture_source before construction.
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
        // Lowering also consumes concrete child/signature nodes. Re-resolving
        // an already materialized output is an identity lookup, including in
        // the frozen view; it must not reopen substitution or fail as unseen.
        resolved_types_.emplace(result, result);
        return result;
    }
    const Type* binding(const Symbol* source) { return resolve(source ? source->type : nullptr); }

    // Indices belong to one retained immutable body, never to an AST address
    // or to a range shared by unrelated bodies. Discovery binds before use.
    bool bind_body(std::shared_ptr<const CheckedTypedBody> body) {
        if (failed() || !body || body->expressions.size() > UINT32_MAX ||
            (body_ && body_ != body) || (!body_ && (snapshot_only_ || publication_frozen_))) {
            failed_ = true;
            return false;
        }
        body_ = std::move(body);
        return true;
    }
    [[nodiscard]] const CheckedTypedBody* body() const noexcept { return body_.get(); }
    const Type* expression_type(const CheckedTypedBody& body, std::uint32_t use) {
        if (!valid_use(body, use) || failed()) return nullptr;
        if (const auto* concrete = reference(body, use)) return resolve(concrete->signature);
        return resolve(body.expressions[use].type);
    }
    bool failed() const noexcept { return failed_ || (graph_ && graph_->failed()); }
    bool publish_reference(const CheckedTypedBody& body, std::uint32_t use, FunctionReference reference) {
        if (failed() || !valid_use(body, use) || snapshot_only_ || publication_frozen_ ||
            !reference.declaration || !reference.signature ||
            reference.signature->kind != TypeKind::TYPE_FUNCTION) {
            failed_ = true;
            return false;
        }
        const auto [found, inserted] = references_.emplace(use, reference);
        if (!inserted && (found->second.declaration != reference.declaration ||
                          found->second.identity != reference.identity ||
                          !type_equal(found->second.signature, reference.signature))) failed_ = true;
        return !failed();
    }
    const FunctionReference* reference(const CheckedTypedBody& body, std::uint32_t use) const {
        if (failed() || !valid_use(body, use)) return nullptr;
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
    [[nodiscard]] std::shared_ptr<CheckedInstanceTypeView> lowering_snapshot(
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) const {
        std::lock_guard guard(lowering_mutex_);
        if (memory) {
            auto snapshot = snapshot_locked(memory);
            if (snapshot) publication_frozen_ = true;
            return snapshot;
        }
        if (!lowering_snapshot_) {
            auto snapshot=snapshot_locked();
            if (!snapshot) return {};
            lowering_snapshot_=std::move(snapshot);
        }
        publication_frozen_ = true;
        return lowering_snapshot_;
    }
    // Only private placement facts change. Declaration/signature/type facts
    // remain the checked collector's immutable authority for every unit.
    [[nodiscard]] std::shared_ptr<CheckedInstanceTypeView> placed_snapshot(
        const std::function<std::optional<std::uint32_t>(std::uint32_t)>& placement) const {
        std::lock_guard guard(lowering_mutex_);
        if (failed()) return {};
        auto snapshot = snapshot_locked();
        if (!snapshot) return {};
        for (auto& [use, reference] : snapshot->references_) {
            (void)use;
            const auto identity = placement(reference.identity);
            if (!identity) return {};
            reference.identity = *identity;
        }
        publication_frozen_ = true;
        return snapshot;
    }
    [[nodiscard]] const auto& references() const noexcept { return references_; }

private:
    [[nodiscard]] bool valid_use(const CheckedTypedBody& body, std::uint32_t use) const noexcept {
        return body_.get() == &body && use < body.expressions.size();
    }
    [[nodiscard]] std::shared_ptr<CheckedInstanceTypeView> snapshot_locked(
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) const {
        if (failed()) return {};
        auto snapshot = component_candidate_make_shared<CheckedInstanceTypeView>(memory, memory);
        snapshot->parameters_ = parameters_;
        snapshot->values_ = values_;
        snapshot->substitution_.parameter_variables = snapshot->parameters_.data();
        snapshot->substitution_.param_types = snapshot->values_.data();
        snapshot->substitution_.count = snapshot->values_.size();
        snapshot->resolved_types_ = resolved_types_;
        if (graph_) {
            std::pmr::unordered_map<const Type*, const Type*> resolved(
                memory ? static_cast<std::pmr::memory_resource*>(memory.get()) : std::pmr::get_default_resource());
            resolved.insert(snapshot->resolved_types_.begin(), snapshot->resolved_types_.end());
            if (!graph_->capture_resolutions(resolved)) return {};
            snapshot->resolved_types_.insert(resolved.begin(), resolved.end());
        }
        snapshot->body_ = body_;
        snapshot->references_ = references_;
        snapshot->failed_ = failed_;
        snapshot->snapshot_only_ = true;
        return snapshot;
    }
    std::vector<const Type*, ComponentCandidateAllocator<const Type*>> parameters_;
    std::vector<Type*, ComponentCandidateAllocator<Type*>> values_;
    TypeSubstitution substitution_{};
    std::unique_ptr<vj::semantic::TypeSubstitutionGraph> graph_;
    // Generic instantiation can ask for the same checked source type from
    // many expression facts. Keep the substitution graph out of that hot
    // loop; the view owns the memo for the lifetime of one instance.
    TypeMap resolved_types_;
    std::shared_ptr<const CheckedTypedBody> body_;
    ReferenceMap references_;
    bool failed_ = false;
    mutable std::mutex lowering_mutex_;
    mutable std::shared_ptr<CheckedInstanceTypeView> lowering_snapshot_;
    mutable bool publication_frozen_ = false;
    bool snapshot_only_ = false;
};

} // namespace vj::engine::cpp
