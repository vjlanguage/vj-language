#pragma once

#include "vj/resolver.hpp"

namespace vj {

/**
 * Move-only owner for an initialized Resolver stored in caller-provided
 * memory. The guard destroys resolver state but never deletes the Resolver or
 * its externally owned SymbolTable, TypeContext, or Arena.
 */
class ResolverGuard {
  public:
    explicit ResolverGuard(Resolver* resolver = nullptr) noexcept : resolver_(resolver) {}
    ~ResolverGuard() noexcept { reset(); }

    ResolverGuard(ResolverGuard const&) = delete;
    ResolverGuard& operator=(ResolverGuard const&) = delete;
    ResolverGuard(ResolverGuard&& other) noexcept : resolver_(other.release()) {}
    ResolverGuard& operator=(ResolverGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] Resolver* raw() const noexcept { return resolver_; }
    [[nodiscard]] Resolver* release() noexcept {
        Resolver* result = resolver_;
        resolver_ = nullptr;
        return result;
    }

    void reset(Resolver* resolver = nullptr) noexcept {
        if (resolver_) resolver_destroy(resolver_);
        resolver_ = resolver;
    }

  private:
    Resolver* resolver_ = nullptr;
};

}  // namespace vj
