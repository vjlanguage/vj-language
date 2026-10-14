#pragma once
/**
 * @file semantic_diag.hpp
 * @brief Phase 6 — C++20 structured-diagnostic wrappers for the VJ semantic error system
 *
 * Provides two components:
 *
 *  1. `SemanticSeverityEnum` / `SemanticCategoryEnum` — scoped `enum class`
 *     mirrors of the C severity and category values.
 *
 *  2. `DiagView` — non-owning read-only wrapper around a `const SemanticError*`
 *     with typed accessors and string_view fields.
 *
 *  3. `DiagCollectorView` — non-owning wrapper around a `SemanticErrorCollector*`
 *     with range-for iteration support (begin/end returning DiagView).
 *
 * Usage:
 * @code
 * using namespace vj;
 * SemanticErrorCollector collector;
 * Arena* arena = arena_create(64 * 1024);
 * semantic_error_collector_init(&collector, arena);
 *
 * // … run semantic analysis …
 *
 * DiagCollectorView dcv(&collector);
 * for (DiagView d : dcv) {
 *     if (d.severity() >= SemanticSeverityEnum::Error) {
 *         // handle error
 *     }
 * }
 * @endcode
 */

#include "vj/semantic_error.hpp"
#include <cassert>
#include <cstddef>
#include <string_view>

namespace vj {

// =============================================================================
// Scoped enums
// =============================================================================

enum class SemanticSeverityEnum : int {
    Hint = SEMANTIC_SEVERITY_HINT,
    Info = SEMANTIC_SEVERITY_INFO,
    Warning = SEMANTIC_SEVERITY_WARNING,
    Error = SEMANTIC_SEVERITY_ERROR,
    Fatal = SEMANTIC_SEVERITY_FATAL,
};

[[nodiscard]] constexpr SemanticSeverity to_c(SemanticSeverityEnum s) noexcept {
    return static_cast<SemanticSeverity>(s);
}
[[nodiscard]] constexpr SemanticSeverityEnum from_c(SemanticSeverity s) noexcept {
    return static_cast<SemanticSeverityEnum>(s);
}

enum class SemanticCategoryEnum : int {
    Type = SEMANTIC_CAT_TYPE,
    Name = SEMANTIC_CAT_NAME,
    Scope = SEMANTIC_CAT_SCOPE,
    ControlFlow = SEMANTIC_CAT_CONTROL_FLOW,
    Declaration = SEMANTIC_CAT_DECLARATION,
    Usage = SEMANTIC_CAT_USAGE,
    Style = SEMANTIC_CAT_STYLE,
};

[[nodiscard]] constexpr SemanticErrorCategory to_c(SemanticCategoryEnum c) noexcept {
    return static_cast<SemanticErrorCategory>(c);
}
[[nodiscard]] constexpr SemanticCategoryEnum from_c(SemanticErrorCategory c) noexcept {
    return static_cast<SemanticCategoryEnum>(c);
}

// =============================================================================
// DiagView — non-owning read-only wrapper around a single SemanticError
// =============================================================================

/**
 * @brief Read-only view over a `SemanticError`.
 *
 * String fields are exposed as `std::string_view` (zero-copy).
 * The underlying storage is owned by the `SemanticErrorCollector`'s arena.
 */
class DiagView {
   public:
    explicit DiagView(const SemanticError* err) noexcept : err_(err) {
        assert(err != nullptr);
    }

    [[nodiscard]] SemanticSeverityEnum severity() const noexcept {
        return from_c(err_->severity);
    }

    [[nodiscard]] SemanticCategoryEnum category() const noexcept {
        return from_c(err_->category);
    }

    [[nodiscard]] int code() const noexcept {
        return static_cast<int>(err_->code);
    }

    [[nodiscard]] std::string_view message() const noexcept {
        return err_->message ? std::string_view(err_->message) : std::string_view{};
    }

    [[nodiscard]] std::string_view identifier() const noexcept {
        if (!err_->identifier || err_->identifier_len == 0) {
            return {};
        }
        return {err_->identifier, err_->identifier_len};
    }

    /** @return true if severity is Error or Fatal. */
    [[nodiscard]] bool is_error() const noexcept {
        return err_->severity == SEMANTIC_SEVERITY_ERROR ||
               err_->severity == SEMANTIC_SEVERITY_FATAL;
    }

    /** @return true if severity is Warning. */
    [[nodiscard]] bool is_warning() const noexcept {
        return err_->severity == SEMANTIC_SEVERITY_WARNING;
    }

    /** @return Number of related-info entries. */
    [[nodiscard]] std::size_t related_count() const noexcept {
        return err_->related_count;
    }

    /** @return Number of fix suggestions. */
    [[nodiscard]] std::size_t fix_count() const noexcept {
        return err_->fix_count;
    }

    /** @return Underlying C pointer (for C API interop). */
    [[nodiscard]] const SemanticError* get() const noexcept {
        return err_;
    }

    // Comparison by severity (useful for std::max_element etc.)
    // HINT(0) < INFO(1) < WARNING(2) < ERROR(3) < FATAL(4)
    [[nodiscard]] bool operator>=(SemanticSeverityEnum rhs) const noexcept {
        return static_cast<int>(err_->severity) >= static_cast<int>(to_c(rhs));
    }

   private:
    const SemanticError* err_;
};

// =============================================================================
// DiagCollectorView — range-for compatible view over a SemanticErrorCollector
// =============================================================================

/**
 * @brief Non-owning range-for wrapper over a `SemanticErrorCollector`.
 *
 * Supports C++20 range-based for loops:
 * @code
 * for (DiagView d : DiagCollectorView(&collector)) { ... }
 * @endcode
 */
class DiagCollectorView {
   public:
    // Iterator
    class Iterator {
       public:
        using value_type = DiagView;
        using difference_type = std::ptrdiff_t;
        using iterator_category = std::random_access_iterator_tag;

        explicit Iterator(const SemanticError* ptr) noexcept : ptr_(ptr) {}

        [[nodiscard]] DiagView operator*() const noexcept {
            return DiagView(ptr_);
        }
        Iterator& operator++() noexcept {
            ++ptr_;
            return *this;
        }
        Iterator operator++(int) noexcept {
            auto tmp = *this;
            ++ptr_;
            return tmp;
        }
        Iterator& operator--() noexcept {
            --ptr_;
            return *this;
        }
        Iterator operator--(int) noexcept {
            auto tmp = *this;
            --ptr_;
            return tmp;
        }

        [[nodiscard]] bool operator==(const Iterator& o) const noexcept {
            return ptr_ == o.ptr_;
        }
        [[nodiscard]] bool operator!=(const Iterator& o) const noexcept {
            return ptr_ != o.ptr_;
        }

        [[nodiscard]] difference_type operator-(const Iterator& o) const noexcept {
            return ptr_ - o.ptr_;
        }

       private:
        const SemanticError* ptr_;
    };

    explicit DiagCollectorView(const SemanticErrorCollector* col) noexcept : col_(col) {
        assert(col != nullptr);
    }

    [[nodiscard]] Iterator begin() const noexcept {
        return Iterator(col_->errors);
    }
    [[nodiscard]] Iterator end() const noexcept {
        return Iterator(col_->errors + col_->error_count);
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return col_->error_count;
    }
    [[nodiscard]] bool empty() const noexcept {
        return col_->error_count == 0;
    }

    [[nodiscard]] bool has_errors() const noexcept {
        return col_->error_count_by_severity > 0 || col_->fatal_count > 0;
    }

    [[nodiscard]] std::size_t error_count() const noexcept {
        return col_->error_count_by_severity;
    }
    [[nodiscard]] std::size_t warning_count() const noexcept {
        return col_->warning_count;
    }

    [[nodiscard]] const SemanticErrorCollector* get() const noexcept {
        return col_;
    }

   private:
    const SemanticErrorCollector* col_;
};

}  // namespace vj
