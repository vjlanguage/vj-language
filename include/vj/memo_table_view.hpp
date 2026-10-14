#pragma once

/**
 * @file memo_table_view.hpp
 * @brief C++20 ownership wrapper for arena-backed parser memoization.
 */

#include "vj/memo_table.hpp"

#include <cstddef>

namespace vj {

namespace parser {

/** Non-owning read-only view for the parser memoization owner. */
class MemoTableView final {
   public:
    explicit MemoTableView(const ::MemoTable* table) noexcept : table_(table) {}

    [[nodiscard]] explicit operator bool() const noexcept { return table_ != nullptr; }
    [[nodiscard]] const ::MemoTable* raw() const noexcept { return table_; }
    [[nodiscard]] const ::Arena* arena() const noexcept { return table_ ? table_->arena : nullptr; }

   private:
    const ::MemoTable* table_;
};

}  // namespace parser

/** Owns initialized MemoTable contents while leaving Arena lifetime external. */
class MemoTableGuard final {
   public:
    explicit MemoTableGuard(MemoTable* table = nullptr) noexcept : table_(table) {}

    MemoTableGuard(const MemoTableGuard&) = delete;
    MemoTableGuard& operator=(const MemoTableGuard&) = delete;

    MemoTableGuard(MemoTableGuard&& other) noexcept : table_(other.table_) {
        other.table_ = nullptr;
    }

    MemoTableGuard& operator=(MemoTableGuard&& other) noexcept {
        if (this != &other) {
            reset();
            table_ = other.table_;
            other.table_ = nullptr;
        }
        return *this;
    }

    ~MemoTableGuard() noexcept { reset(); }

    [[nodiscard]] explicit operator bool() const noexcept { return table_ != nullptr; }
    [[nodiscard]] MemoTable* raw() const noexcept { return table_; }

    [[nodiscard]] MemoTable* release() noexcept {
        MemoTable* table = table_;
        table_ = nullptr;
        return table;
    }

    void reset(MemoTable* table = nullptr) noexcept {
        if (table_) {
            memo_table_destroy(table_);
        }
        table_ = table;
    }

   private:
    MemoTable* table_ = nullptr;
};

}  // namespace vj
