#pragma once

#include "vj/type.hpp"
#include <memory_resource>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace vj::semantic {

// One immutable substitution environment shared by discovery and lowering.
// Inputs and parameter names are borrowed from the admitted source owner;
// constructed nodes belong to context.arena. Neither owner may expire during use.
// Borrowed pointer/count arrays must have live backing storage for their counts;
// the graph validates entry shapes, not arbitrary pointer addresses or capacity.
class TypeSubstitutionGraph final {
public:
    TypeSubstitutionGraph(TypeContext& context, const TypeSubstitution& substitution)
        : context_(context), substitution_(substitution) {}
    TypeSubstitutionGraph(const TypeSubstitutionGraph&) = delete;
    TypeSubstitutionGraph& operator=(const TypeSubstitutionGraph&) = delete;

    Type* resolve(Type* type);
    bool failed() const noexcept { return failed_; }
    // Capture existing mappings and the transitive materialized output closure.
    // No substitution, source mutation or arena allocation occurs here.
    bool capture_resolutions(std::pmr::unordered_map<const Type*, const Type*>& output) const;

private:
    bool prepare(Type* root);
    bool edges(Type* type, std::pmr::vector<Type*>& children, bool& changed, std::size_t edge_budget) const;
    Type* replacement(Type* variable) const;
    Type* resolve_impl(Type* type, size_t depth);
    Type* failure();
    bool parameters(TypeParam*& output, const TypeParam* input, size_t count, size_t depth);
    bool references(Type**& output, Type* const* input, size_t count, size_t depth);
    template<class T> T* copy(const T* input, size_t count);

    TypeContext& context_;
    const TypeSubstitution& substitution_;
    std::unordered_map<const Type*, Type*> nodes_;
    std::unordered_set<const Type*> resolving_variables_;
    std::unordered_map<const Type*, bool> affected_;
    std::unordered_map<const Type*, std::vector<const Type*>> parents_;
    bool environment_checked_ = false;
    size_t edge_count_ = 0;
    bool failed_ = false;
};

} // namespace vj::semantic
