#include "vj/compiled_borrow_budget.hpp"
#include "vj/native_stack_remaining.hpp"

#include <array>
#include "doctest/doctest.h"
#include <memory>
#include <thread>

using namespace vj::engine::cpp;

TEST_CASE("compiled borrow budget limits") {
    static_assert(continuation_native_frame_bytes(0) == 128);
    static_assert(continuation_native_frame_bytes(3) == 160);
    CompiledBorrowBudget budget;
    {
        std::array<std::unique_ptr<CompiledBorrowGuard>, 8> borrows;
        for (auto& borrow : borrows) {
            borrow = std::make_unique<CompiledBorrowGuard>(budget, 128, 1024 * 1024);
            REQUIRE(borrow->entered());
        }
        REQUIRE((budget.depth() == 8 && budget.bytes() == 1024));
        CompiledBorrowGuard denied(budget, 128, 1024 * 1024);
        REQUIRE((!denied.entered() && budget.depth() == 8));
    }
    REQUIRE((budget.depth() == 0 && budget.bytes() == 0));
    {
        CompiledBorrowGuard first(budget, 64 * 1024, 1024 * 1024);
        CompiledBorrowGuard second(budget, 64 * 1024, 1024 * 1024);
        CompiledBorrowGuard denied(budget, 128, 1024 * 1024);
        REQUIRE((first.entered() && second.entered() && !denied.entered()));
    }
    {
        CompiledBorrowGuard oversized(budget, 64 * 1024 + 1, 1024 * 1024);
        CompiledBorrowGuard no_stack(budget, 128, 0);
        CompiledBorrowGuard invalid_frame(budget, 0, 1024 * 1024);
        const auto minimum = 128 + CompiledBorrowBudget::unwind_reserve +
            CompiledBorrowBudget::runtime_allowance;
        CompiledBorrowGuard insufficient(budget, 128, minimum - 1);
        REQUIRE((!oversized.entered() && !no_stack.entered() && !invalid_frame.entered() && !insufficient.entered()));
        CompiledBorrowGuard exact(budget, 128, minimum);
        REQUIRE(exact.entered());
    }
    REQUIRE((budget.depth() == 0 && budget.bytes() == 0));
#if defined(__APPLE__) || defined(__linux__)
    REQUIRE(current_thread_stack_remaining() > 0);
    bool worker_has_stack = false;
    std::thread worker([&] { worker_has_stack = current_thread_stack_remaining() > 0; });
    worker.join();
    REQUIRE(worker_has_stack);
#endif
}
