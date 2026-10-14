#pragma once

#include <functional>
#include <utility>

#include "vj/scope.hpp"
#include "vj/scope_impl.hpp"

namespace vj {

/**
 * Non-owning C++20 view over a semantic scope.
 *
 * Scope lifetime remains owned by the semantic scope tree. Iteration uses the
 * typed implementation visitors, so C++ callers do not need to provide a
 * legacy callback plus `void*` userdata pair.
 */
class ScopeView {
  public:
    constexpr ScopeView() noexcept = default;
    explicit constexpr ScopeView(Scope* scope) noexcept : scope_(scope) {}

    [[nodiscard]] constexpr bool valid() const noexcept { return scope_ != nullptr; }
    [[nodiscard]] constexpr Scope* raw() const noexcept { return scope_; }
    [[nodiscard]] ScopeType type() const noexcept {
        return scope_ ? vj::semantic::scope_type(scope_) : SCOPE_GLOBAL;
    }
    [[nodiscard]] uint32_t depth() const noexcept {
        return scope_ ? vj::semantic::scope_depth(scope_) : 0;
    }
    [[nodiscard]] uint32_t local_count() const noexcept {
        return scope_ ? vj::semantic::scope_local_count(scope_) : 0;
    }

    template <typename Fn>
    void for_each_symbol(Fn&& fn) const {
        if (!scope_) return;
        vj::semantic::scope_foreach_symbol(scope_,
                                           [&fn](Symbol* symbol) { fn(symbol); });
    }

    template <typename Fn>
    void for_each_child(Fn&& fn) const {
        if (!scope_) return;
        vj::semantic::scope_foreach_child(scope_, [&fn](Scope* child) { fn(ScopeView(child)); });
    }

  private:
    Scope* scope_ = nullptr;
};

}  // namespace vj
