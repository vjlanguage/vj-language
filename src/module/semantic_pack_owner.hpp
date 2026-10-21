#pragma once

#include "vj/module.hpp"
#include "vj/semantic_body_store.hpp"
#include <memory>
#include <vector>

namespace vj::semantic {

// One unpublished allocation region and every non-arena resource built in it.
// The loader acquires this owner only with a fully prepared cache publication.
struct SemanticPackOwner final {
    Arena* arena = arena_create(16 * 1024);
    std::vector<VJModule*> modules;
    std::vector<std::unique_ptr<SemanticBodyStore>> stores;

    SemanticPackOwner() = default;
    SemanticPackOwner(const SemanticPackOwner&) = delete;
    SemanticPackOwner& operator=(const SemanticPackOwner&) = delete;
    ~SemanticPackOwner() {
        for (auto* module : modules) {
            if (module->semantic_symbol_table) {
                symbol_table_destroy(static_cast<SymbolTable*>(module->semantic_symbol_table));
                module->semantic_symbol_table = nullptr;
            }
            module_free(module);
        }
        stores.clear();
        if (arena) arena_destroy(arena);
    }
};

// Internal registry; compiler ownership tests inspect generations directly.
struct SemanticPackOwners final {
    std::vector<std::unique_ptr<SemanticPackOwner>> packs;
};

} // namespace vj::semantic
