#pragma once

#include "vj/checked_body_catalogue.hpp"
#include <memory>
#include <unordered_map>

struct Type;
struct Symbol;
struct ASTDecl;
struct VjPackageManifest;

namespace vj::semantic {
// A checked static edge, independent of callable/body discovery. Module uses
// the package's relocatable identity; generation is the admitted context hash.
struct SemanticModuleDependency final {
    std::string module;
    std::string generation;
    bool operator==(const SemanticModuleDependency&) const = default;
};
// The owning loader/TypeContext must outlive every user, just as for its
// semantic symbol table. Destruction of these views never dereferences Type*.
struct SemanticBodyBindings final {
    std::vector<Type*> types;
    std::unordered_map<std::string, std::string> module_paths;
};
struct SemanticBodyStore final {
    body_image::Catalogue catalogue;
    std::vector<SemanticModuleDependency> dependencies;
    std::shared_ptr<const SemanticBodyBindings> bindings;
    // The nearest manifest already authenticated at pack admission. A null
    // snapshot preserves proved absence, independently of incoming resolvers.
    std::shared_ptr<const VjPackageManifest> manifest;
    std::unordered_map<const ASTDecl*, body_image::DeclarationRef> declarations;
    std::unordered_map<const Symbol*, body_image::SymbolRef> symbols;
};

// Equivalent pack scopes can spell the same admitted module differently.
// A cache collision must preserve the ordered canonical dependency witness.
inline bool semantic_dependency_tables_equal(const SemanticBodyStore& left,
                                            const SemanticBodyStore& right) {
    if (!left.bindings || !right.bindings || left.dependencies.size() != right.dependencies.size() ||
        left.dependencies.size() > (1u << 20)) return false;
    for (std::size_t i = 0; i < left.dependencies.size(); ++i) {
        const auto& a = left.dependencies[i];
        const auto& b = right.dependencies[i];
        const auto a_path = left.bindings->module_paths.find(a.module);
        const auto b_path = right.bindings->module_paths.find(b.module);
        if (a_path == left.bindings->module_paths.end() || b_path == right.bindings->module_paths.end() ||
            a_path->second != b_path->second || a.generation != b.generation) return false;
    }
    return true;
}
} // namespace vj::semantic
