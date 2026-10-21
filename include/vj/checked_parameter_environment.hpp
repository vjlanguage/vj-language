#pragma once

#include "vj/type.hpp"
#include <span>
#include <tuple>
#include <vector>
#include <unordered_map>

namespace vj::semantic {

struct CheckedParameterBound final {
    const Type* variable;
    const Type* constraint;
};

// Borrowed checked declaration facts. Names and wire rows provide no assumptions.
class CheckedParameterEnvironment final {
    std::unordered_map<const Type*,const Type*> bounds_;
    bool valid_=true;
    using ProofKey=std::tuple<const Type*,const Type*,std::uint32_t,std::uint32_t>;
    struct ProofState {
        std::size_t remaining=1u<<20;
        std::vector<ProofKey> active;
    };
    bool prove(TypeContext*,const Type*,const Type*,ProofState&) const;
public:
    explicit CheckedParameterEnvironment(std::span<const CheckedParameterBound>);
    bool valid() const {return valid_;}
    bool satisfies(TypeContext*,const Type*,const Type*) const;
};

Type* type_instantiate(TypeContext*,Type*,Type**,std::size_t,
                      std::span<const CheckedParameterBound> = {});
} // namespace vj::semantic
