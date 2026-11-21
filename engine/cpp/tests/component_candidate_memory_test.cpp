#ifdef NDEBUG
#undef NDEBUG
#endif
#include "vj/component_candidate_memory.hpp"
#include "support/isolated_module_runner.hpp"
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <fstream>
#include <memory>
#include <memory_resource>
#include <thread>
#include <unordered_map>
#include <vector>

using vj::engine::cpp::ComponentCandidateMemory;

namespace {

class FailingResource final : public std::pmr::memory_resource {
    void* do_allocate(std::size_t, std::size_t) override { throw std::bad_alloc{}; }
    void do_deallocate(void*, std::size_t, std::size_t) override { assert(false); }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

void module_outputs_have_distinct_owners() {
    const std::filesystem::path requested = "/evidence/profile.json";
    const auto first = vj::test::module_output_path(
        "candidate_capture", "VJ_TEST_HTTP_TIER_PROFILE_FILE", requested);
    const auto second = vj::test::module_output_path(
        "candidate_publication", "VJ_TEST_HTTP_TIER_PROFILE_FILE", requested);
    const auto other_output = vj::test::module_output_path(
        "candidate_capture", "VJ_TEST_HTTP_TIER_FAULT_PROBE_FILE", requested);
    assert(first != second && first != other_output && second != other_output);
    assert(first.filename() == requested.filename());
    if (const char* output_path = std::getenv("VJ_TEST_MODULE_OUTPUT_PROBE_FILE")) {
        std::ofstream output(output_path, std::ios::binary | std::ios::trunc);
        assert(output.good());
        output << "module_outputs_have_distinct_owners\n";
        output.close();
        assert(output.good());
        assert(std::filesystem::is_regular_file(output_path));
    }
}

void allocation_limit_preserves_accounting() {
    ComponentCandidateMemory memory(64);
    void* allocation = memory.allocate(32, 64);
    assert(reinterpret_cast<std::uintptr_t>(allocation) % 64 == 0);
    assert(memory.reserved_bytes() == 32);
    bool limited = false;
    try { (void)memory.allocate(33); }
    catch (const ComponentCandidateMemory::LimitExceeded& failure) {
        limited = failure.requested_bytes() == 33 && failure.reserved_bytes() == 32 &&
            failure.owner_reserved_bytes() == 32 && failure.limit_bytes() == 64 &&
            failure.function_index() == UINT32_MAX;
    }
    assert(limited && memory.reserved_bytes() == 32);
    memory.deallocate(allocation, 32, 64);
    assert(memory.reserved_bytes() == 0 && memory.peak_reserved_bytes() == 32);
}

void pmr_index_releases_all_reservations() {
    ComponentCandidateMemory memory(4096);
    {
        std::pmr::unordered_multimap<int, int> index{&memory};
        index.emplace(3, 4);
        assert(index.find(3) != index.end() && memory.reserved_bytes() > 0);
    }
    assert(memory.reserved_bytes() == 0);
}

void owners_compete_for_one_shared_budget() {
    ComponentCandidateMemory memory(64);
    {
        std::pmr::polymorphic_allocator<std::uint64_t> first{&memory};
        std::pmr::polymorphic_allocator<std::uint64_t> second{&memory};
        auto* first_allocation = first.allocate(4);
        auto* second_allocation = second.allocate(4);
        assert(memory.reserved_bytes() == 64);
        bool limited = false;
        try { (void)first.allocate(1); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
        assert(limited && memory.reserved_bytes() == 64);
        first.deallocate(first_allocation, 4);
        second.deallocate(second_allocation, 4);
    }
    assert(memory.reserved_bytes() == 0);
}

void child_and_parent_share_aggregate_budget() {
    auto parent = std::make_shared<ComponentCandidateMemory>(4096);
    auto original_cache = parent->reserve_external(64);
    const auto owner_bytes_before_child = parent->reserved_bytes();
    auto child = ComponentCandidateMemory::create_child_owner(parent);
    assert(child && child->reserved_bytes() == 0);
    const auto child_owner_bytes = parent->reserved_bytes() - owner_bytes_before_child;
    assert(child_owner_bytes > 0);
    {
        std::pmr::polymorphic_allocator<std::uint64_t> allocator{child.get()};
        auto* allocation = allocator.allocate(16);
        assert(child->reserved_bytes() == sizeof(std::uint64_t) * 16);
        assert(parent->budget_reserved_bytes() ==
            parent->reserved_bytes() + child->reserved_bytes());
        bool limited = false;
        try {
            (void)allocator.allocate(parent->limit_bytes() - parent->budget_reserved_bytes() + 1);
        } catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
        assert(limited && child->reserved_bytes() == sizeof(std::uint64_t) * 16);
        allocator.deallocate(allocation, 16);
    }
    assert(child->reserved_bytes() == 0 && parent->reserved_bytes() > original_cache.bytes());
    child.reset();
    assert(parent->reserved_bytes() == owner_bytes_before_child);
    assert(parent->budget_reserved_bytes() == parent->reserved_bytes());
    original_cache.reset();
    assert(parent->budget_reserved_bytes() == 0);
}

void child_owner_creation_respects_parent_budget() {
    auto parent = std::make_shared<ComponentCandidateMemory>(128);
    auto exhausted = parent->reserve_external(128);
    assert(exhausted.bytes() == 128);
    bool limited = false;
    try { (void)ComponentCandidateMemory::create_child_owner(parent); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
    assert(limited && parent->reserved_bytes() == 128 && parent->budget_peak_reserved_bytes() == 128);
}

void upstream_failure_rolls_back_live_reservation() {
    FailingResource failing;
    ComponentCandidateMemory memory(64, &failing);
    bool upstream_failed = false;
    try { (void)memory.allocate(16); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { assert(false); }
    catch (const std::bad_alloc&) { upstream_failed = true; }
    assert(upstream_failed && memory.reserved_bytes() == 0 && memory.peak_reserved_bytes() == 16);
}

void concurrent_allocations_keep_accounting_bounded() {
    ComponentCandidateMemory memory(256);
    std::vector<std::thread> threads;
    for (unsigned index = 0; index < 8; ++index) {
        threads.emplace_back([&] {
            for (unsigned iteration = 0; iteration < 1000; ++iteration) {
                void* allocation = memory.allocate(16);
                memory.deallocate(allocation, 16);
            }
        });
    }
    for (auto& thread : threads) thread.join();
    assert(memory.reserved_bytes() == 0 && memory.peak_reserved_bytes() <= 256);
}

void mandatory_admission_reclaims_optional_scratch() {
    ComponentCandidateMemory memory(64);
    auto checked_state = memory.reserve_external(48);
    std::atomic<bool> scratch_ready{false};
    std::atomic<bool> optional_admission_denied{false};
    std::thread compiler([&] {
        auto scratch = memory.reserve_optional_external(16);
        scratch_ready.store(true, std::memory_order_release);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (memory.core_admission_waiters() == 0) {
            assert(std::chrono::steady_clock::now() < deadline);
            std::this_thread::yield();
        }
        try {
            auto extra = memory.reserve_optional_external(1);
            assert(false && "optional scratch must yield to checked-state admission");
        } catch (const ComponentCandidateMemory::LimitExceeded&) {
            optional_admission_denied.store(true, std::memory_order_release);
        }
        scratch.reset();
    });
    while (!scratch_ready.load(std::memory_order_acquire)) std::this_thread::yield();
    auto checked_plan = memory.reserve_external(16);
    compiler.join();
    assert(optional_admission_denied.load(std::memory_order_acquire));
    assert(memory.optional_reserved_bytes() == 0);
    assert(memory.budget_reserved_bytes() == 64);
    checked_plan.reset();
    checked_state.reset();
    assert(memory.budget_reserved_bytes() == 0);
}

void mandatory_admission_never_waits_on_own_optional_scratch() {
    ComponentCandidateMemory memory(64);
    auto checked_state = memory.reserve_external(48);
    auto scratch = memory.reserve_optional_external(16);
    bool limited = false;
    try { (void)memory.reserve_external(1); }
    catch (const ComponentCandidateMemory::LimitExceeded& failure) {
        limited = failure.requested_bytes() == 1 && failure.reserved_bytes() == 64 &&
            failure.limit_bytes() == 64;
    }
    assert(limited && memory.core_admission_waiters() == 0);
    scratch.reset();
    auto checked_plan = memory.reserve_external(16);
    checked_plan.reset();
    checked_state.reset();
    assert(memory.budget_reserved_bytes() == 0);
}


constexpr vj::test::IsolatedModule modules[] = {
    {"module_outputs_have_distinct_owners", module_outputs_have_distinct_owners},
    {"allocation_limit_preserves_accounting", allocation_limit_preserves_accounting},
    {"pmr_index_releases_all_reservations", pmr_index_releases_all_reservations},
    {"owners_compete_for_one_shared_budget", owners_compete_for_one_shared_budget},
    {"child_and_parent_share_aggregate_budget", child_and_parent_share_aggregate_budget},
    {"child_owner_creation_respects_parent_budget", child_owner_creation_respects_parent_budget},
    {"upstream_failure_rolls_back_live_reservation", upstream_failure_rolls_back_live_reservation},
    {"concurrent_allocations_keep_accounting_bounded", concurrent_allocations_keep_accounting_bounded},
    {"mandatory_admission_reclaims_optional_scratch", mandatory_admission_reclaims_optional_scratch},
    {"mandatory_admission_never_waits_on_own_optional_scratch", mandatory_admission_never_waits_on_own_optional_scratch},
};

} // namespace

int main(int argc, char** argv) {
    return vj::test::run_isolated_modules(argc, argv, modules);
}
