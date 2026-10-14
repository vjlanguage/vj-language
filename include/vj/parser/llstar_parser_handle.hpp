#pragma once

/**
 * @file llstar_parser_handle.hpp
 * @brief Move-only ownership handle for the arena-backed LL(*) parser.
 */

#include "vj/parser/llstar_parser_impl.hpp"

namespace vj::parser {

/**
 * Owns the initialised parser state while the parser object itself remains
 * arena-backed. The arena owns parser storage; this handle owns the parser's
 * non-arena state that must be released before the arena is reclaimed.
 */
class LLStarParserHandle {
public:
    explicit LLStarParserHandle(::LLStarParser* parser) noexcept : parser_(parser) {}

    ~LLStarParserHandle() noexcept { reset(); }

    LLStarParserHandle(const LLStarParserHandle&) = delete;
    LLStarParserHandle& operator=(const LLStarParserHandle&) = delete;

    LLStarParserHandle(LLStarParserHandle&& other) noexcept : parser_(other.parser_) {
        other.parser_ = nullptr;
    }

    LLStarParserHandle& operator=(LLStarParserHandle&& other) noexcept {
        if (this == &other) {
            return *this;
        }
        reset();
        parser_ = other.parser_;
        other.parser_ = nullptr;
        return *this;
    }

    [[nodiscard]] ::LLStarParser* get() const noexcept { return parser_; }

    [[nodiscard]] bool valid() const noexcept { return parser_ != nullptr; }

    void reset() noexcept {
        if (parser_) {
            llstar_parser_destroy_impl(parser_);
            parser_ = nullptr;
        }
    }

private:
    ::LLStarParser* parser_ = nullptr;
};

}  // namespace vj::parser
