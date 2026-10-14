#pragma once

/**
 * @file semantic_analyzer_view.hpp
 * @brief C++20 ownership wrapper for the semantic analyzer.
 */

#include <type_traits>

struct SemanticAnalyzer;
void semantic_analyzer_destroy(SemanticAnalyzer* analyzer);

namespace vj {

/**
 * Move-only owner for an analyzer created with semantic_analyzer_create().
 * TypeContext and Arena remain externally owned dependencies.
 */
class SemanticAnalyzerGuard final {
   public:
    explicit SemanticAnalyzerGuard(::SemanticAnalyzer* analyzer = nullptr) noexcept
        : analyzer_(analyzer) {}
    ~SemanticAnalyzerGuard() noexcept { reset(); }

    SemanticAnalyzerGuard(const SemanticAnalyzerGuard&) = delete;
    SemanticAnalyzerGuard& operator=(const SemanticAnalyzerGuard&) = delete;
    SemanticAnalyzerGuard(SemanticAnalyzerGuard&& other) noexcept : analyzer_(other.release()) {}
    SemanticAnalyzerGuard& operator=(SemanticAnalyzerGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::SemanticAnalyzer* raw() const noexcept { return analyzer_; }
    [[nodiscard]] ::SemanticAnalyzer* release() noexcept {
        ::SemanticAnalyzer* result = analyzer_;
        analyzer_ = nullptr;
        return result;
    }

    void reset(::SemanticAnalyzer* analyzer = nullptr) noexcept {
        if (analyzer_) semantic_analyzer_destroy(analyzer_);
        analyzer_ = analyzer;
    }

   private:
    ::SemanticAnalyzer* analyzer_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<SemanticAnalyzerGuard>);
static_assert(std::is_move_constructible_v<SemanticAnalyzerGuard>);

}  // namespace vj
