#include "doctest/doctest.h"
#include <pthread.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include "isolated_doctest.hpp"

static std::atomic<unsigned> thread_creation_calls{0};
static std::atomic<unsigned> thread_creation_failure_call{0};
static int create_thread_with_initial_failure(pthread_t* thread, const pthread_attr_t* attributes,
    void* (*entry)(void*), void* context) {
    if (thread_creation_calls.fetch_add(1) == thread_creation_failure_call.load()) return EAGAIN;
    return pthread_create(thread, attributes, entry, context);
}

#define pthread_create create_thread_with_initial_failure
#include "vj/checked_component_program.hpp"
#undef pthread_create
#include "vj/component_candidate_retry.hpp"

using namespace vj::engine::cpp;

// Construct the owner without publishing a checked program; this test only
// exercises compiler-pool ownership and does not execute a program.
struct ComponentOwnerAccess {
    using Type = std::shared_ptr<CheckedComponentProgram> (*)(
        std::shared_ptr<const CheckedSourceProgram>, std::shared_ptr<ComponentCandidateMemory>);
    friend Type owner_factory(ComponentOwnerAccess);
};
template<class Tag, typename Tag::Type value> struct PrivateTestAccess {
    friend typename Tag::Type owner_factory(Tag) { return value; }
};
template struct PrivateTestAccess<ComponentOwnerAccess, &CheckedComponentProgram::create_owner>;

static void compiler_pool_recovers_after_thread_creation_failure() {
    thread_creation_calls.store(0);
    thread_creation_failure_call.store(0);
    auto owner = owner_factory(ComponentOwnerAccess{})({}, {});
    if (owner->compiler_pool() != nullptr) std::abort();

    ComponentCandidateRetry retry;
    const ComponentCandidateRetry::TimePoint now{};
    retry.submitted(1);
    retry.out_of_memory(now);
    if (retry.eligible(1, now) || !retry.eligible(1, now + ComponentCandidateRetry::pressure_delay)) std::abort();
    auto* recovered = owner->compiler_pool();
    if (!recovered || !recovered->available() || recovered->worker_count() == 0) std::abort();
    const auto calls_after_recovery = thread_creation_calls.load();
    if (owner->compiler_pool() != recovered || thread_creation_calls.load() != calls_after_recovery) std::abort();
    std::puts("compiler pool recovers after thread creation failure");
}

static void deferred_worker_does_not_create_nested_pool() {
    thread_creation_calls.store(1);
    thread_creation_failure_call.store(0);
    auto owner = owner_factory(ComponentOwnerAccess{})({}, {});
    CheckedComponentProgram::CompilerPool outer({}, 1);
    const auto before = thread_creation_calls.load();
    bool has_nested_pool = true;
    (void)outer.submit([&] {
        has_nested_pool = owner->deferred_body_compiler_pool() != nullptr;
        return CheckedExecutableBodyJobRegistry::Result{};
    });
    if (has_nested_pool || thread_creation_calls.load() != before) std::abort();
    auto* external = owner->deferred_body_compiler_pool();
    if (!external || !external->available() || thread_creation_calls.load() <= before) std::abort();
    std::puts("deferred worker avoids nested compiler pool");
}

static void candidate_pool_keeps_one_worker_for_serial_jobs() {
    thread_creation_calls.store(1);
    thread_creation_failure_call.store(0);
    constexpr auto stack = CheckedComponentProgram::CompilerPool::worker_stack_size_bytes;
    auto memory = std::make_shared<ComponentCandidateMemory>(64U * 1024U * 1024U);
    {
        CheckedComponentProgram::CompilerPool pool(memory, 8);
        if (pool.worker_count() != 1 || memory->budget_reserved_bytes() >= 2 * stack) std::abort();
        (void)pool.submit([] { return CheckedExecutableBodyJobRegistry::Result{}; });
        if (pool.worker_count() != 1 || memory->budget_reserved_bytes() >= 2 * stack) std::abort();
    }
    if (memory->budget_reserved_bytes() != 0) std::abort();
}

static void compiler_pool_grows_for_parallel_jobs(bool budgeted) {
    thread_creation_calls.store(1);
    thread_creation_failure_call.store(0);
    constexpr auto stack = CheckedComponentProgram::CompilerPool::worker_stack_size_bytes;
    auto memory = budgeted ? std::make_shared<ComponentCandidateMemory>(64U * 1024U * 1024U) : nullptr;
    {
        CheckedComponentProgram::CompilerPool pool(memory, 8);
        if (pool.worker_count() != 1 || pool.worker_capacity() != 8) std::abort();
        std::mutex mutex;
        std::condition_variable ready;
        bool first_started = false, second_started = false, release = false;
        auto first = pool.submit_async([&] {
            std::unique_lock lock(mutex);
            first_started = true;
            ready.notify_all();
            ready.wait(lock, [&] { return release; });
            return CheckedExecutableBodyJobRegistry::Result{};
        });
        {
            std::unique_lock lock(mutex);
            if (!ready.wait_for(lock, std::chrono::seconds(5), [&] { return first_started; })) std::abort();
        }
        auto second = pool.submit_async([&] {
            std::lock_guard lock(mutex);
            second_started = true;
            ready.notify_all();
            return CheckedExecutableBodyJobRegistry::Result{};
        });
        {
            std::unique_lock lock(mutex);
            if (!ready.wait_for(lock, std::chrono::seconds(5), [&] { return second_started; })) std::abort();
            release = true;
        }
        ready.notify_all();
        (void)first.get();
        (void)second.get();
        if (pool.worker_count() != 2 || (memory && memory->budget_reserved_bytes() < 2 * stack)) std::abort();
    }
    if (memory && memory->budget_reserved_bytes() != 0) std::abort();
}

static void candidate_pool_runs_queued_job_when_growth_exceeds_budget() {
    thread_creation_calls.store(1);
    thread_creation_failure_call.store(0);
    constexpr auto stack = CheckedComponentProgram::CompilerPool::worker_stack_size_bytes;
    auto memory = std::make_shared<ComponentCandidateMemory>(stack + 1024U * 1024U);
    {
        CheckedComponentProgram::CompilerPool pool(memory, 8);
        std::mutex mutex;
        std::condition_variable ready;
        bool first_started = false, release = false;
        std::atomic<bool> second_ran{false};
        auto first = pool.submit_async([&] {
            std::unique_lock lock(mutex);
            first_started = true;
            ready.notify_all();
            ready.wait(lock, [&] { return release; });
            return CheckedExecutableBodyJobRegistry::Result{};
        });
        {
            std::unique_lock lock(mutex);
            if (!ready.wait_for(lock, std::chrono::seconds(5), [&] { return first_started; })) std::abort();
        }
        auto second = pool.submit_async([&] {
            second_ran.store(true);
            return CheckedExecutableBodyJobRegistry::Result{};
        });
        if (pool.worker_count() != 1 || pool.pending_jobs() != 1) std::abort();
        {
            std::lock_guard lock(mutex);
            release = true;
        }
        ready.notify_all();
        (void)first.get();
        (void)second.get();
        if (!second_ran.load() || memory->budget_reserved_bytes() > memory->limit_bytes()) std::abort();
    }
    if (memory->budget_reserved_bytes() != 0) std::abort();
}

static void candidate_pool_runs_queued_job_when_thread_creation_fails() {
    thread_creation_calls.store(1);
    thread_creation_failure_call.store(2);
    auto memory = std::make_shared<ComponentCandidateMemory>(64U * 1024U * 1024U);
    {
        CheckedComponentProgram::CompilerPool pool(memory, 8);
        std::mutex mutex;
        std::condition_variable ready;
        bool first_started = false, release = false;
        std::atomic<bool> second_ran{false};
        auto first = pool.submit_async([&] {
            std::unique_lock lock(mutex);
            first_started = true;
            ready.notify_all();
            ready.wait(lock, [&] { return release; });
            return CheckedExecutableBodyJobRegistry::Result{};
        });
        {
            std::unique_lock lock(mutex);
            if (!ready.wait_for(lock, std::chrono::seconds(5), [&] { return first_started; })) std::abort();
        }
        auto second = pool.submit_async([&] {
            second_ran.store(true);
            return CheckedExecutableBodyJobRegistry::Result{};
        });
        if (thread_creation_calls.load() != 3 || pool.worker_count() != 1 || pool.pending_jobs() != 1) std::abort();
        {
            std::lock_guard lock(mutex);
            release = true;
        }
        ready.notify_all();
        (void)first.get();
        (void)second.get();
        if (!second_ran.load()) std::abort();
    }
    if (memory->budget_reserved_bytes() != 0) std::abort();
    thread_creation_failure_call.store(0);
}

TEST_CASE("compiler_pool_recovers_after_thread_creation_failure") {
    compiler_pool_recovers_after_thread_creation_failure();
}

TEST_CASE("deferred_worker_does_not_create_nested_pool") {
    deferred_worker_does_not_create_nested_pool();
}

TEST_CASE("candidate_pool_keeps_one_worker_for_serial_jobs") {
    candidate_pool_keeps_one_worker_for_serial_jobs();
}

TEST_CASE("candidate_pool_grows_for_parallel_jobs") {
    compiler_pool_grows_for_parallel_jobs(true);
}

TEST_CASE("source_pool_grows_for_parallel_jobs") {
    compiler_pool_grows_for_parallel_jobs(false);
}

TEST_CASE("candidate_pool_runs_queued_job_when_growth_exceeds_budget") {
    candidate_pool_runs_queued_job_when_growth_exceeds_budget();
}

TEST_CASE("candidate_pool_runs_queued_job_when_thread_creation_fails") {
    candidate_pool_runs_queued_job_when_thread_creation_fails();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "compiler pool recovery");
}
