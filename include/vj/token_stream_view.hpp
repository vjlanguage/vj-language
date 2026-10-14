#pragma once

/**
 * @file token_stream_view.hpp
 * @brief C++20 ownership wrapper for the arena-backed token stream.
 *
 * TokenStream storage belongs to the caller-provided Arena. This guard owns
 * the initialized stream contents and clears them before the arena is
 * destroyed; it does not own the Arena or the TokenStream allocation itself.
 */

#include "vj/token_stream.hpp"
#include "vj/parser/token_view.hpp"

#include <cstddef>

namespace vj {

namespace parser {

/** Non-owning read-only access to parser-owned token-stream state. */
class TokenStreamView final {
   public:
    explicit TokenStreamView(const ::TokenStream* stream) noexcept : stream_(stream) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stream_ != nullptr; }
    [[nodiscard]] const ::TokenStream* raw() const noexcept { return stream_; }
    [[nodiscard]] std::size_t position() const noexcept { return stream_ ? stream_->position : 0; }
    [[nodiscard]] ParserTokenView current() const noexcept {
        return stream_ ? ParserTokenView::from(token_stream_LA(const_cast<::TokenStream*>(stream_), 1))
                       : ParserTokenView{};
    }

   private:
    const ::TokenStream* stream_;
};

}  // namespace parser

class TokenStreamGuard final {
   public:
    explicit TokenStreamGuard(TokenStream* stream = nullptr) noexcept : stream_(stream) {}

    TokenStreamGuard(const TokenStreamGuard&) = delete;
    TokenStreamGuard& operator=(const TokenStreamGuard&) = delete;

    TokenStreamGuard(TokenStreamGuard&& other) noexcept : stream_(other.stream_) {
        other.stream_ = nullptr;
    }

    TokenStreamGuard& operator=(TokenStreamGuard&& other) noexcept {
        if (this != &other) {
            reset();
            stream_ = other.stream_;
            other.stream_ = nullptr;
        }
        return *this;
    }

    ~TokenStreamGuard() noexcept { reset(); }

    [[nodiscard]] explicit operator bool() const noexcept { return stream_ != nullptr; }
    [[nodiscard]] TokenStream* raw() const noexcept { return stream_; }

    [[nodiscard]] TokenStream* release() noexcept {
        TokenStream* stream = stream_;
        stream_ = nullptr;
        return stream;
    }

    void reset(TokenStream* stream = nullptr) noexcept {
        if (stream_) {
            token_stream_destroy(stream_);
        }
        stream_ = stream;
    }

   private:
    TokenStream* stream_ = nullptr;
};

}  // namespace vj
