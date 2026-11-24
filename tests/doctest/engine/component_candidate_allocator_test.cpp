#include "vj/component_candidate_allocator.hpp"
#include "vj/checked_executable_body_jobs.hpp"
#include "vj/checked_component_program.hpp"
#include "isolated_doctest.hpp"
#include "doctest/doctest.h"
#include <atomic>
#include <memory>
#include <string>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <thread>
#include <vector>

using namespace vj::engine::cpp;
using Vector = std::vector<int, ComponentCandidateAllocator<int>>;
static_assert(std::is_nothrow_move_assignable_v<Vector>);

static void allocator_move_copy_and_lifetime() {
    auto first = std::make_shared<ComponentCandidateMemory>(1024);
    auto second = std::make_shared<ComponentCandidateMemory>(1024);
    std::weak_ptr<ComponentCandidateMemory> first_lifetime = first;
    {
        Vector source{ComponentCandidateAllocator<int>{first}};
        source.assign({1, 2, 3, 4});
        Vector destination{ComponentCandidateAllocator<int>{second}};
        destination.assign({7, 8});
        destination = std::move(source);
        REQUIRE_UNARY(destination.get_allocator().memory() == first);
        REQUIRE_UNARY(destination.size() == 4 && destination[2] == 3 && second->reserved_bytes() == 0);

        Vector explicit_copy{destination, ComponentCandidateAllocator<int>{second}};
        REQUIRE_UNARY(explicit_copy == destination && second->reserved_bytes() > 0);
        destination.swap(explicit_copy);
        REQUIRE_UNARY(destination.get_allocator().memory() == second && explicit_copy.get_allocator().memory() == first);

        auto denied = std::make_shared<ComponentCandidateMemory>(0);
        bool limited = false;
        try { Vector impossible{explicit_copy, ComponentCandidateAllocator<int>{denied}}; }
        catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
        REQUIRE_UNARY(limited && denied->reserved_bytes() == 0 && explicit_copy[0] == 1);
        first.reset();
        REQUIRE_UNARY(!first_lifetime.expired());
    }
    REQUIRE_UNARY(first_lifetime.expired() && second->reserved_bytes() == 0);

}

static void external_reservation_transfer_and_limit() {
    ComponentCandidateMemory external(64);
    {
        auto stack = external.reserve_external(48);
        REQUIRE_UNARY(stack.bytes() == 48 && external.reserved_bytes() == 48);
        bool external_limit = false;
        try { (void)external.allocate(17, alignof(std::max_align_t)); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { external_limit = true; }
        REQUIRE_UNARY(external_limit && external.reserved_bytes() == 48);
        auto transferred = std::move(stack);
        REQUIRE_UNARY(stack.bytes() == 0 && transferred.bytes() == 48);
        transferred.reset();
        REQUIRE_UNARY(external.reserved_bytes() == 0);
    }
    REQUIRE_UNARY(external.peak_reserved_bytes() == 48);

}

static void candidate_string_and_capture_resource_ownership() {
    auto diagnostic_memory = std::make_shared<ComponentCandidateMemory>(256);
    {
        ComponentCandidateString diagnostic{ComponentCandidateAllocator<char>{diagnostic_memory}};
        diagnostic.assign(96, 'd');
        REQUIRE_UNARY(diagnostic.size() == 96 && diagnostic_memory->reserved_bytes() >= 97);
        const auto retained = diagnostic_memory->reserved_bytes();
        auto too_small = std::make_shared<ComponentCandidateMemory>(8);
        ComponentCandidateString rejected{ComponentCandidateAllocator<char>{too_small}};
        bool diagnostic_limited = false;
        try { rejected.assign(96, 'x'); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { diagnostic_limited = true; }
        REQUIRE_UNARY(diagnostic_limited && too_small->reserved_bytes() == 0);
        REQUIRE_UNARY(std::string_view{diagnostic} == std::string_view{std::string(96, 'd')} &&
            diagnostic_memory->reserved_bytes() == retained);
    }
    REQUIRE_UNARY(diagnostic_memory->reserved_bytes() == 0);

    auto capture_memory = std::make_shared<ComponentCandidateMemory>(256);
    {
        auto roots = std::make_shared<CheckedExecutableBodyResources::CandidateCaptureTypeRoots>(
            ComponentCandidateAllocator<std::uint32_t>{capture_memory});
        roots->push_back(17);
        auto captures = std::make_shared<const CheckedExecutableBodyResources::CandidateCaptures>(1);
        CheckedExecutableBodyResources relocated{{}, captures, {}, roots};
        REQUIRE_UNARY(relocated.coherent() && relocated.capture_type_roots().size() == 1 &&
            relocated.capture_type_roots()[0] == 17 && capture_memory->reserved_bytes() > 0);
        CheckedExecutableBodyResources ambiguous{{}, captures,
            std::make_shared<const std::vector<std::uint32_t>>(1), roots};
        REQUIRE_UNARY(!ambiguous.coherent());
    }
    REQUIRE_UNARY(capture_memory->reserved_bytes() == 0);

}

static void compiler_pool_submissions_and_memory_limits() {
    constexpr std::size_t compiler_stack = 8U * 1024U * 1024U;
    auto pool_memory = std::make_shared<ComponentCandidateMemory>(2U * compiler_stack);
    {
        CheckedComponentProgram::CompilerPool pool(pool_memory, 1);
        REQUIRE_UNARY(pool.available() && pool.worker_count() == 1);
        REQUIRE_UNARY(pool_memory->reserved_bytes() >= compiler_stack);
        unsigned invoked = 0;
        const auto result = pool.submit([&] {
            ++invoked;
            return CheckedExecutableBodyJobRegistry::Result{
                nullptr, std::string(96, 'q'), false, {}};
        });
        REQUIRE_UNARY(invoked == 1 && result.error == std::string(96, 'q'));
        std::atomic<bool> async_started{false};
        std::atomic<bool> release_async{false};
        auto async = pool.submit_async([&] {
            async_started.store(true, std::memory_order_release);
            while (!release_async.load(std::memory_order_acquire)) std::this_thread::yield();
            return CheckedExecutableBodyJobRegistry::Result{nullptr, "async complete", false, {}};
        });
        while (!async_started.load(std::memory_order_acquire)) std::this_thread::yield();
        REQUIRE_UNARY(async.valid() && !async.ready());
        release_async.store(true, std::memory_order_release);
        while (!async.ready()) std::this_thread::yield();
        const auto async_result = async.get();
        REQUIRE_UNARY(!async.valid() && async_result.error == "async complete");

        struct CallbackOwner final {
            std::atomic<bool> callback_started{false};
            std::atomic<bool> release_callback{false};
            std::atomic<bool> callback_completed{false};
            int sentinel = 73;
        };
        auto callback_owner = std::make_shared<CallbackOwner>();
        std::weak_ptr<CallbackOwner> callback_lifetime = callback_owner;
        const auto notify_after_ready = [](void* context) noexcept {
            auto* owner = static_cast<CallbackOwner*>(context);
            owner->callback_started.store(true, std::memory_order_release);
            while (!owner->release_callback.load(std::memory_order_acquire)) std::this_thread::yield();
            REQUIRE_UNARY(owner->sentinel == 73);
            owner->callback_completed.store(true, std::memory_order_release);
        };
        auto callback_job = pool.submit_async(
            [owner = callback_owner] {
                REQUIRE_UNARY(owner->sentinel == 73);
                return CheckedExecutableBodyJobRegistry::Result{};
            }, {}, CheckedComponentProgram::CompilerPool::WorkKind::Compiler,
            notify_after_ready, callback_owner.get());
        callback_owner.reset();
        const auto callback_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!callback_job.ready() && std::chrono::steady_clock::now() < callback_deadline)
            std::this_thread::yield();
        REQUIRE_UNARY(callback_job.ready());
        auto observed_callback_owner = callback_lifetime.lock();
        while (observed_callback_owner &&
               !observed_callback_owner->callback_started.load(std::memory_order_acquire) &&
               std::chrono::steady_clock::now() < callback_deadline) {
            observed_callback_owner = callback_lifetime.lock();
            std::this_thread::yield();
        }
        REQUIRE_UNARY(observed_callback_owner &&
            observed_callback_owner->callback_started.load(std::memory_order_acquire));
        observed_callback_owner.reset();
        std::atomic<bool> get_returned{false};
        std::thread consumer([&] {
            (void)callback_job.get();
            get_returned.store(true, std::memory_order_release);
        });
        while (!get_returned.load(std::memory_order_acquire) &&
               std::chrono::steady_clock::now() < callback_deadline)
            std::this_thread::yield();
        const bool get_returned_before_callback = get_returned.load(std::memory_order_acquire);
        REQUIRE_UNARY(!callback_lifetime.expired());
        if (auto owner = callback_lifetime.lock())
            owner->release_callback.store(true, std::memory_order_release);
        for (;;) {
            auto owner = callback_lifetime.lock();
            if (!owner) break;
            if (owner->callback_completed.load(std::memory_order_acquire)) break;
            REQUIRE_UNARY(std::chrono::steady_clock::now() < callback_deadline);
            std::this_thread::yield();
        }
        consumer.join();
        REQUIRE_UNARY(get_returned_before_callback);
        while (!callback_lifetime.expired() && std::chrono::steady_clock::now() < callback_deadline)
            std::this_thread::yield();
        REQUIRE_UNARY(callback_lifetime.expired());

        bool exception_propagated = false;
        try {
            (void)pool.submit([]() -> CheckedExecutableBodyJobRegistry::Result {
                throw std::runtime_error("compiler task failure");
            });
        } catch (const std::runtime_error&) { exception_propagated = true; }
        REQUIRE_UNARY(exception_propagated);
    }
    REQUIRE_UNARY(pool_memory->reserved_bytes() == 0);

    constexpr std::size_t saturated_pool_budget = 9U * 1024U * 1024U;
    auto saturated_pool_memory = std::make_shared<ComponentCandidateMemory>(saturated_pool_budget);
    {
        CheckedComponentProgram::CompilerPool pool(saturated_pool_memory, 2);
        REQUIRE_UNARY(pool.available() && pool.worker_count() == 1);
        const auto remaining = saturated_pool_budget - saturated_pool_memory->reserved_bytes();
        void* hold = saturated_pool_memory->allocate(remaining, alignof(std::max_align_t));
        unsigned invoked = 0;
        bool task_rejected = false;
        try { (void)pool.submit([&] {
            ++invoked;
            return CheckedExecutableBodyJobRegistry::Result{nullptr, "must not run on caller", false, {}};
        }); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { task_rejected = true; }
        REQUIRE_UNARY(task_rejected && invoked == 0);
        saturated_pool_memory->deallocate(hold, remaining, alignof(std::max_align_t));
    }
    REQUIRE_UNARY(saturated_pool_memory->reserved_bytes() == 0);
}

TEST_CASE("allocator_move_copy_and_lifetime") {
    allocator_move_copy_and_lifetime();
}

TEST_CASE("external_reservation_transfer_and_limit") {
    external_reservation_transfer_and_limit();
}

TEST_CASE("candidate_string_and_capture_resource_ownership") {
    candidate_string_and_capture_resource_ownership();
}

TEST_CASE("compiler_pool_submissions_and_memory_limits") {
    compiler_pool_submissions_and_memory_limits();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "candidate allocator");
}
