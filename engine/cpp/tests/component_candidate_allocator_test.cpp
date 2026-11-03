#include "vj/component_candidate_allocator.hpp"
#include "vj/checked_executable_body_jobs.hpp"
#include "vj/checked_component_program.hpp"
#include <cassert>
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

int main() {
    auto first = std::make_shared<ComponentCandidateMemory>(1024);
    auto second = std::make_shared<ComponentCandidateMemory>(1024);
    std::weak_ptr<ComponentCandidateMemory> first_lifetime = first;
    {
        Vector source{ComponentCandidateAllocator<int>{first}};
        source.assign({1, 2, 3, 4});
        Vector destination{ComponentCandidateAllocator<int>{second}};
        destination.assign({7, 8});
        destination = std::move(source);
        assert(destination.get_allocator().memory() == first);
        assert(destination.size() == 4 && destination[2] == 3 && second->reserved_bytes() == 0);

        Vector explicit_copy{destination, ComponentCandidateAllocator<int>{second}};
        assert(explicit_copy == destination && second->reserved_bytes() > 0);
        destination.swap(explicit_copy);
        assert(destination.get_allocator().memory() == second && explicit_copy.get_allocator().memory() == first);

        auto denied = std::make_shared<ComponentCandidateMemory>(0);
        bool limited = false;
        try { Vector impossible{explicit_copy, ComponentCandidateAllocator<int>{denied}}; }
        catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
        assert(limited && denied->reserved_bytes() == 0 && explicit_copy[0] == 1);
        first.reset();
        assert(!first_lifetime.expired());
    }
    assert(first_lifetime.expired() && second->reserved_bytes() == 0);

    ComponentCandidateMemory external(64);
    {
        auto stack = external.reserve_external(48);
        assert(stack.bytes() == 48 && external.reserved_bytes() == 48);
        bool external_limit = false;
        try { (void)external.allocate(17, alignof(std::max_align_t)); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { external_limit = true; }
        assert(external_limit && external.reserved_bytes() == 48);
        auto transferred = std::move(stack);
        assert(stack.bytes() == 0 && transferred.bytes() == 48);
        transferred.reset();
        assert(external.reserved_bytes() == 0);
    }
    assert(external.peak_reserved_bytes() == 48);

    auto diagnostic_memory = std::make_shared<ComponentCandidateMemory>(256);
    {
        ComponentCandidateString diagnostic{ComponentCandidateAllocator<char>{diagnostic_memory}};
        diagnostic.assign(96, 'd');
        assert(diagnostic.size() == 96 && diagnostic_memory->reserved_bytes() >= 97);
        const auto retained = diagnostic_memory->reserved_bytes();
        auto too_small = std::make_shared<ComponentCandidateMemory>(8);
        ComponentCandidateString rejected{ComponentCandidateAllocator<char>{too_small}};
        bool diagnostic_limited = false;
        try { rejected.assign(96, 'x'); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { diagnostic_limited = true; }
        assert(diagnostic_limited && too_small->reserved_bytes() == 0);
        assert(std::string_view{diagnostic} == std::string_view{std::string(96, 'd')} &&
            diagnostic_memory->reserved_bytes() == retained);
    }
    assert(diagnostic_memory->reserved_bytes() == 0);

    auto capture_memory = std::make_shared<ComponentCandidateMemory>(256);
    {
        auto roots = std::make_shared<CheckedExecutableBodyResources::CandidateCaptureTypeRoots>(
            ComponentCandidateAllocator<std::uint32_t>{capture_memory});
        roots->push_back(17);
        auto captures = std::make_shared<const std::vector<VjCppScalarCfgCapture>>(1);
        CheckedExecutableBodyResources relocated{{}, captures, {}, roots};
        assert(relocated.coherent() && relocated.capture_type_roots().size() == 1 &&
            relocated.capture_type_roots()[0] == 17 && capture_memory->reserved_bytes() > 0);
        CheckedExecutableBodyResources ambiguous{{}, captures,
            std::make_shared<const std::vector<std::uint32_t>>(1), roots};
        assert(!ambiguous.coherent());
    }
    assert(capture_memory->reserved_bytes() == 0);

    constexpr std::size_t compiler_stack = 8U * 1024U * 1024U;
    auto pool_memory = std::make_shared<ComponentCandidateMemory>(2U * compiler_stack);
    {
        CheckedComponentProgram::CompilerPool pool(pool_memory, 1);
        assert(pool.available() && pool.worker_count() == 1);
        assert(pool_memory->reserved_bytes() >= compiler_stack);
        unsigned invoked = 0;
        const auto result = pool.submit([&] {
            ++invoked;
            return CheckedExecutableBodyJobRegistry::Result{
                nullptr, std::string(96, 'q'), false, {}};
        });
        assert(invoked == 1 && result.error == std::string(96, 'q'));
        std::atomic<bool> async_started{false};
        std::atomic<bool> release_async{false};
        auto async = pool.submit_async([&] {
            async_started.store(true, std::memory_order_release);
            while (!release_async.load(std::memory_order_acquire)) std::this_thread::yield();
            return CheckedExecutableBodyJobRegistry::Result{nullptr, "async complete", false, {}};
        });
        while (!async_started.load(std::memory_order_acquire)) std::this_thread::yield();
        assert(async.valid() && !async.ready());
        release_async.store(true, std::memory_order_release);
        while (!async.ready()) std::this_thread::yield();
        const auto async_result = async.get();
        assert(!async.valid() && async_result.error == "async complete");
        bool exception_propagated = false;
        try {
            (void)pool.submit([]() -> CheckedExecutableBodyJobRegistry::Result {
                throw std::runtime_error("compiler task failure");
            });
        } catch (const std::runtime_error&) { exception_propagated = true; }
        assert(exception_propagated);
    }
    assert(pool_memory->reserved_bytes() == 0);

    constexpr std::size_t saturated_pool_budget = 9U * 1024U * 1024U;
    auto saturated_pool_memory = std::make_shared<ComponentCandidateMemory>(saturated_pool_budget);
    {
        CheckedComponentProgram::CompilerPool pool(saturated_pool_memory, 2);
        assert(pool.available() && pool.worker_count() == 1);
        const auto remaining = saturated_pool_budget - saturated_pool_memory->reserved_bytes();
        void* hold = saturated_pool_memory->allocate(remaining, alignof(std::max_align_t));
        unsigned invoked = 0;
        bool task_rejected = false;
        try { (void)pool.submit([&] {
            ++invoked;
            return CheckedExecutableBodyJobRegistry::Result{nullptr, "must not run on caller", false, {}};
        }); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { task_rejected = true; }
        assert(task_rejected && invoked == 0);
        saturated_pool_memory->deallocate(hold, remaining, alignof(std::max_align_t));
    }
    assert(saturated_pool_memory->reserved_bytes() == 0);
}
