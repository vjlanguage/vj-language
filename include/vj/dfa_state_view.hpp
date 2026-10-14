#pragma once

/**
 * @file dfa_state_view.hpp
 * @brief C++20 typed DFA transition overloads.
 */

#include "vj/parser/dfa_state_impl.hpp"

#include <type_traits>

namespace vj::parser {

/** Non-owning typed view over an arena-owned DFA state. */
class DfaStateView final {
   public:
    explicit DfaStateView(DFAState* state) noexcept : state_(state) {}

    [[nodiscard]] bool valid() const noexcept { return state_ != nullptr; }

    [[nodiscard]] bool add_transition(DFATokenKind token, DFAState* target,
                                      Arena* arena) const noexcept {
        return dfa_state_add_transition_impl(state_, token, target, arena);
    }

    [[nodiscard]] DFAState* transition(DFATokenKind token) const noexcept {
        return dfa_state_get_transition_impl(state_, token);
    }

    [[nodiscard]] DFAState* raw() const noexcept { return state_; }

   private:
    DFAState* state_;
};

static_assert(std::is_trivially_copyable_v<DfaStateView>);

}  // namespace vj::parser

bool dfa_state_add_transition(DFAState* state, DFATokenKind token_type,
                              DFAState* target, Arena* arena);
DFAState* dfa_state_get_transition(const DFAState* state, DFATokenKind token_type);
