#pragma once
/**
 * @file parse_state.hpp
 * @brief VJ Language LL(*) parse state — C++20 type declarations
 *
 * Migration target for src/parser/parse_state.c (404 LOC).
 * ParseState is owned by the LL(*) parser path. It provides token stream,
 * memoization, error, and prediction state for grammar-driven parsing.
 *
 * Design: RAII wrapper around the arena-backed ParseState allocation.
 * The arena owns the storage; this handle owns the initialised state contents
 * and guarantees that they are released before the arena is destroyed.
 */

#include "vj/parse_state.hpp"   // C ParseState typedef
#include "vj/arena.hpp"         // Arena
#include "vj/token_stream.hpp"  // TokenStream
#include "vj/token_stream_view.hpp"
#include "vj/memo_table_view.hpp"
#include "vj/parser/token_view.hpp"


namespace vj::parser {

/**
 * @brief Non-owning typed access view over the ABI parse-state record.
 *
 * C++ parser code should use this view instead of reaching into the public C
 * layout directly. The view does not extend any pointed-to object's lifetime;
 * ownership remains with ParseStateHandle/Arena and the existing C ABI.
 */
class ParseStateView {
   public:
    explicit ParseStateView(::ParseState* state) noexcept : state_(state) {}

    [[nodiscard]] bool valid() const noexcept { return state_ != nullptr; }
    [[nodiscard]] ::TokenStream* stream() const noexcept {
        return state_ ? state_->stream : nullptr;
    }
    [[nodiscard]] ::MemoTable* memo() const noexcept {
        return state_ ? state_->memo : nullptr;
    }
    [[nodiscard]] bool memoization_enabled() const noexcept {
        return state_ && parse_state_memoization_enabled(state_);
    }
    [[nodiscard]] TokenStreamView stream_view() const noexcept {
        return TokenStreamView(stream());
    }
    [[nodiscard]] MemoTableView memo_view() const noexcept {
        return MemoTableView(memo());
    }
    [[nodiscard]] ParserTokenView current_token() const noexcept {
        return stream_view().current();
    }
    [[nodiscard]] ParserTokenView lookahead(int k) const noexcept {
        if (!stream() || k <= 0) {
            return {};
        }
        return ParserTokenView::from(token_stream_LA(stream(), k));
    }
    [[nodiscard]] ::ErrorContext* errors() const noexcept {
        return state_ ? state_->errors : nullptr;
    }
    [[nodiscard]] ::Arena* arena() const noexcept {
        return state_ ? state_->arena : nullptr;
    }
    void set_errors(::ErrorContext* errors) const noexcept {
        if (state_) state_->errors = errors;
    }

   private:
    ::ParseState* state_ = nullptr;
};

// ============================================================================
// RAII handle for ParseState
// ============================================================================

/**
 * @brief Owning RAII wrapper around C ParseState.
 *
 * Allocates the ParseState from the Arena (arena-owned lifetime).
 * destroy() is called automatically in the destructor via the Arena.
 */
class ParseStateHandle {
   public:
    /// Create and initialise a ParseState for the given token stream.
    ParseStateHandle(::TokenStream* stream, ::Arena* arena) noexcept;

    /// Destroy (calls parse_state_destroy if needed, then resets ptr).
    ~ParseStateHandle() noexcept;

    ParseStateHandle(const ParseStateHandle&) = delete;
    ParseStateHandle& operator=(const ParseStateHandle&) = delete;
    ParseStateHandle(ParseStateHandle&& other) noexcept;
    ParseStateHandle& operator=(ParseStateHandle&& other) noexcept;

    // -----------------------------------------------------------------------
    // Accessors
    // -----------------------------------------------------------------------

    [[nodiscard]] bool valid() const noexcept {
        return state_ != nullptr;
    }
    [[nodiscard]] ParseStateView view() const noexcept { return ParseStateView(state_); }

    // Delegated getters that mirror the C API (parse_state_get_*)
    [[nodiscard]] int recursion_depth() const noexcept;
    [[nodiscard]] int max_recursion_depth() const noexcept;
    [[nodiscard]] bool memoization_enabled() const noexcept;
    [[nodiscard]] ParserTokenView current_token() const noexcept;

   private:
    ::ParseState* state_ = nullptr;
    ::Arena* arena_ = nullptr;  // Non-owning; Arena owns the memory
};

}  // namespace vj::parser
