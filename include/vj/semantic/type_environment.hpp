#pragma once

#include "vj/semantic/type.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace vj::semantic {

class TypeEnvironment {
   public:
    explicit TypeEnvironment(TypeEnvironment* parent = nullptr) : parent_(parent) {}

    void define(std::string_view name, vj::types::TypeRef type);

    std::optional<vj::types::TypeRef> lookup(std::string_view name) const;

    TypeEnvironment* parent() const {
        return parent_;
    }

   private:
    TypeEnvironment* parent_;
    std::unordered_map<std::string, vj::types::TypeRef> bindings_;
};

}  // namespace vj::semantic
