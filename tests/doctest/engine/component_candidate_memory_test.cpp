#include "vj/component_candidate_memory.hpp"
#include "isolated_doctest.hpp"
#include "support/isolated_module_runner.hpp"
#include <atomic>
#include "doctest/doctest.h"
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
    void do_deallocate(void*, std::size_t, std::size_t) override { REQUIRE_UNARY(false); }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }
};

TEST_CASE("module_outputs_have_distinct_owners") {
    const std::filesystem::path requested = "/evidence/profile.json";
    const auto first = vj::test::module_output_path(
        "candidate_capture", "VJ_TEST_HTTP_TIER_PROFILE_FILE", requested);
    const auto second = vj::test::module_output_path(
        "candidate_publication", "VJ_TEST_HTTP_TIER_PROFILE_FILE", requested);
    const auto other_output = vj::test::module_output_path(
        "candidate_capture", "VJ_TEST_HTTP_TIER_FAULT_PROBE_FILE", requested);
    REQUIRE_UNARY(first != second && first != other_output && second != other_output);
    REQUIRE_UNARY(first.filename() == requested.filename());
    if (const char* output_path = std::getenv("VJ_TEST_MODULE_OUTPUT_PROBE_FILE")) {
        std::ofstream output(output_path, std::ios::binary | std::ios::trunc);
        REQUIRE_UNARY(output.good());
        output << "module_outputs_have_distinct_owners\n";
        output.close();
        REQUIRE_UNARY(output.good());
        REQUIRE_UNARY(std::filesystem::is_regular_file(output_path));
    }
}

TEST_CASE("allocation_limit_preserves_accounting") {
    ComponentCandidateMemory memory(64);
    void* allocation = memory.allocate(32, 64);
    REQUIRE_UNARY(reinterpret_cast<std::uintptr_t>(allocation) % 64 == 0);
    REQUIRE_UNARY(memory.reserved_bytes() == 32);
    bool limited = false;
    try { (void)memory.allocate(33); }
    catch (const ComponentCandidateMemory::LimitExceeded& failure) {
        limited = failure.requested_bytes() == 33 && failure.reserved_bytes() == 32 &&
            failure.owner_reserved_bytes() == 32 && failure.limit_bytes() == 64 &&
            failure.function_index() == UINT32_MAX;
    }
    REQUIRE_UNARY(limited && memory.reserved_bytes() == 32);
    memory.deallocate(allocation, 32, 64);
    REQUIRE_UNARY(memory.reserved_bytes() == 0 && memory.peak_reserved_bytes() == 32);
}

TEST_CASE("pmr_index_releases_all_reservations") {
    ComponentCandidateMemory memory(4096);
    {
        std::pmr::unordered_multimap<int, int> index{&memory};
        index.emplace(3, 4);
        REQUIRE_UNARY(index.find(3) != index.end() && memory.reserved_bytes() > 0);
    }
    REQUIRE_UNARY(memory.reserved_bytes() == 0);
}

TEST_CASE("owners_compete_for_one_shared_budget") {
    ComponentCandidateMemory memory(64);
    {
        std::pmr::polymorphic_allocator<std::uint64_t> first{&memory};
        std::pmr::polymorphic_allocator<std::uint64_t> second{&memory};
        auto* first_allocation = first.allocate(4);
        auto* second_allocation = second.allocate(4);
        REQUIRE_UNARY(memory.reserved_bytes() == 64);
        bool limited = false;
        try { (void)first.allocate(1); }
        catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
        REQUIRE_UNARY(limited && memory.reserved_bytes() == 64);
        first.deallocate(first_allocation, 4);
        second.deallocate(second_allocation, 4);
    }
    REQUIRE_UNARY(memory.reserved_bytes() == 0);
}

TEST_CASE("child_and_parent_share_aggregate_budget") {
    auto parent = std::make_shared<ComponentCandidateMemory>(4096);
    auto original_cache = parent->reserve_external(64);
    const auto owner_bytes_before_child = parent->reserved_bytes();
    auto child = ComponentCandidateMemory::create_child_owner(parent);
    REQUIRE_UNARY(child && child->reserved_bytes() == 0);
    const auto child_owner_bytes = parent->reserved_bytes() - owner_bytes_before_child;
    REQUIRE_UNARY(child_owner_bytes > 0);
    {
        std::pmr::polymorphic_allocator<std::uint64_t> allocator{child.get()};
        auto* allocation = allocator.allocate(16);
        REQUIRE_UNARY(child->reserved_bytes() == sizeof(std::uint64_t) * 16);
        REQUIRE_UNARY(parent->budget_reserved_bytes() ==
            parent->reserved_bytes() + child->reserved_bytes());
        bool limited = false;
        try {
            (void)allocator.allocate(parent->limit_bytes() - parent->budget_reserved_bytes() + 1);
        } catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
        REQUIRE_UNARY(limited && child->reserved_bytes() == sizeof(std::uint64_t) * 16);
        allocator.deallocate(allocation, 16);
    }
    REQUIRE_UNARY(child->reserved_bytes() == 0 && parent->reserved_bytes() > original_cache.bytes());
    child.reset();
    REQUIRE_UNARY(parent->reserved_bytes() == owner_bytes_before_child);
    REQUIRE_UNARY(parent->budget_reserved_bytes() == parent->reserved_bytes());
    original_cache.reset();
    REQUIRE_UNARY(parent->budget_reserved_bytes() == 0);
}

TEST_CASE("child_owner_creation_respects_parent_budget") {
    auto parent = std::make_shared<ComponentCandidateMemory>(128);
    auto exhausted = parent->reserve_external(128);
    REQUIRE_UNARY(exhausted.bytes() == 128);
    bool limited = false;
    try { (void)ComponentCandidateMemory::create_child_owner(parent); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { limited = true; }
    REQUIRE_UNARY(limited && parent->reserved_bytes() == 128 && parent->budget_peak_reserved_bytes() == 128);
}

TEST_CASE("upstream_failure_rolls_back_live_reservation") {
    FailingResource failing;
    ComponentCandidateMemory memory(64, &failing);
    bool upstream_failed = false;
    try { (void)memory.allocate(16); }
    catch (const ComponentCandidateMemory::LimitExceeded&) { REQUIRE_UNARY(false); }
    catch (const std::bad_alloc&) { upstream_failed = true; }
    REQUIRE_UNARY(upstream_failed && memory.reserved_bytes() == 0 && memory.peak_reserved_bytes() == 16);
}

TEST_CASE("concurrent_allocations_keep_accounting_bounded") {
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
    REQUIRE_UNARY(memory.reserved_bytes() == 0 && memory.peak_reserved_bytes() <= 256);
}

TEST_CASE("mandatory_admission_reclaims_optional_scratch") {
    ComponentCandidateMemory memory(64);
    auto checked_state = memory.reserve_external(48);
    std::atomic<bool> scratch_ready{false};
    std::atomic<bool> optional_admission_denied{false};
    std::thread compiler([&] {
        auto scratch = memory.reserve_optional_external(16);
        scratch_ready.store(true, std::memory_order_release);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (memory.core_admission_waiters() == 0) {
            REQUIRE_UNARY(std::chrono::steady_clock::now() < deadline);
            std::this_thread::yield();
        }
        try {
            auto extra = memory.reserve_optional_external(1);
            REQUIRE_UNARY(false && "optional scratch must yield to checked-state admission");
        } catch (const ComponentCandidateMemory::LimitExceeded&) {
            optional_admission_denied.store(true, std::memory_order_release);
        }
        scratch.reset();
    });
    while (!scratch_ready.load(std::memory_order_acquire)) std::this_thread::yield();
    auto checked_plan = memory.reserve_external(16);
    compiler.join();
    REQUIRE_UNARY(optional_admission_denied.load(std::memory_order_acquire));
    REQUIRE_UNARY(memory.optional_reserved_bytes() == 0);
    REQUIRE_UNARY(memory.budget_reserved_bytes() == 64);
    checked_plan.reset();
    checked_state.reset();
    REQUIRE_UNARY(memory.budget_reserved_bytes() == 0);
}

TEST_CASE("mandatory_admission_never_waits_on_own_optional_scratch") {
    ComponentCandidateMemory memory(64);
    auto checked_state = memory.reserve_external(48);
    auto scratch = memory.reserve_optional_external(16);
    bool limited = false;
    try { (void)memory.reserve_external(1); }
    catch (const ComponentCandidateMemory::LimitExceeded& failure) {
        limited = failure.requested_bytes() == 1 && failure.reserved_bytes() == 64 &&
            failure.limit_bytes() == 64;
    }
    REQUIRE_UNARY(limited && memory.core_admission_waiters() == 0);
    scratch.reset();
    auto checked_plan = memory.reserve_external(16);
    checked_plan.reset();
    checked_state.reset();
    REQUIRE_UNARY(memory.budget_reserved_bytes() == 0);
}



} // namespace

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "GA");
}
