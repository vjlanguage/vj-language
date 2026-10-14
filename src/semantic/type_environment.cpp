#include "vj/semantic/type_environment.hpp"
#include <string_view>
#include "vj/semantic/type.hpp"
#include <string>
#include <optional>
namespace vj::semantic {

void TypeEnvironment::define(std::string_view name, vj::types::TypeRef type) {
    bindings_[std::string(name)] = type;
}

std::optional<vj::types::TypeRef> TypeEnvironment::lookup(std::string_view name) const {
    auto it = bindings_.find(std::string(name));
    if (it != bindings_.end()) {
        return it->second;
    }

    if (parent_ != nullptr) {
        return parent_->lookup(name);
    }

    return std::nullopt;
}

}  // namespace vj::semantic
