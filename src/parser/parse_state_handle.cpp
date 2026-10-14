/**
 * @file parse_state_handle.cpp
 * @brief RAII ownership boundary for the arena-backed parser state.
 */

#include "vj/parser/parse_state.hpp"

#include "vj/parser/parse_state_impl.hpp"
#include "vj/parser/token_stream_impl.hpp"

namespace vj::parser {

ParseStateHandle::ParseStateHandle(TokenStream* stream, Arena* arena) noexcept
    : state_(parse_state_create_impl(stream, arena)), arena_(arena) {
    if (!state_) {
        arena_ = nullptr;
    }
}

ParseStateHandle::~ParseStateHandle() noexcept {
    if (state_) {
        parse_state_destroy_impl(state_);
    }
}

ParseStateHandle::ParseStateHandle(ParseStateHandle&& other) noexcept
    : state_(other.state_), arena_(other.arena_) {
    other.state_ = nullptr;
    other.arena_ = nullptr;
}

ParseStateHandle& ParseStateHandle::operator=(ParseStateHandle&& other) noexcept {
    if (this == &other) {
        return *this;
    }
    if (state_) {
        parse_state_destroy_impl(state_);
    }
    state_ = other.state_;
    arena_ = other.arena_;
    other.state_ = nullptr;
    other.arena_ = nullptr;
    return *this;
}

int ParseStateHandle::recursion_depth() const noexcept {
    return parse_state_recursion_depth_impl(state_);
}

int ParseStateHandle::max_recursion_depth() const noexcept {
    return parse_state_max_recursion_impl(state_);
}

bool ParseStateHandle::memoization_enabled() const noexcept {
    return parse_state_memoization_enabled_impl(state_);
}

ParserTokenView ParseStateHandle::current_token() const noexcept {
    return view().current_token();
}

}  // namespace vj::parser
